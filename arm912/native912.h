#pragma once
#include "interpreter.h"
#include "hot910.h"
namespace arm912 {
using namespace armv4t;
// Called only for the four sampled ARM9 regions. Use the current decoded
// instruction, even for RAM overlays. Never fuse across retirement points.
template<class BusT>
inline Path step(CPUState& c, BusT& bus, const Instr& i, bool passed,
                 bool trace, uint32_t& cycles, Interpreter::Result& result) {
    if (trace) return Trace;
    if (i.thumb || c.cpsr.t) return Thumb;
    if (!passed) {
        cycles=1; result=Interpreter::Result::Normal; c.R[15]+=4;
        return Skipped;
    }
    if (i.is_undefined) return Other;
    using O=IrOp;
    uint32_t cost=1;
    Path path=Alu;
    if (i.op==O::B || i.op==O::BL) {
        if(i.op==O::BL) c.R[14]=i.pc+4;
        c.R[15]=i.branch_target;
        cycles=3; result=Interpreter::Result::Branched;
        return Branch;
    }
    if (i.op==O::LDR || i.op==O::LDRB) {
        const auto& m=i.mem;
        if(i.rd==15) return Pc;
        if (!m.pre_indexed || m.writeback || m.by_register) return Address;
        uint32_t a=m.rn==15?i.pc+8:c.R[m.rn];
        a=m.add?a+m.imm_offset:a-m.imm_offset;
        bool word=i.op==O::LDR;
        if(word && (a&3)) return Address;
        cost=2+bus.access_cycles(a,word?4:1,false);
        c.R[i.rd]=word?bus.read32(a):bus.read8(a);
        path=Load;
    } else {
        switch(i.op) {
        case O::CMP: case O::MOV: case O::ADD: case O::SUB:
        case O::AND: case O::ORR: case O::EOR: case O::BIC: break;
        default: return Other;
        }
        if(i.op!=O::CMP && i.set_flags) return Flags;
        if(i.rd==15 || i.rn==15) return Pc;
        uint32_t a=c.R[i.rn],b=i.op2.imm_value;
        if(i.op2.kind==Op2::Kind::Shifted) {
            const auto& s=i.op2.shifted;
            if(s.rm==15) return Pc;
            if(s.by_register || s.imm_or_rs>=32) return Shift;
            b=c.R[s.rm];
            if(s.type==ShiftType::LSL) b<<=s.imm_or_rs;
            else if(s.type==ShiftType::LSR && s.imm_or_rs) b>>=s.imm_or_rs;
            else return Shift;
        }
        switch(i.op) {
        case O::CMP: {
            uint32_t d=a-b;
            c.cpsr.n=d>>31; c.cpsr.z=d==0; c.cpsr.c=a>=b;
            c.cpsr.v=((a^b)&(a^d))>>31;
            break;
        }
        case O::MOV: c.R[i.rd]=b; break;
        case O::ADD: c.R[i.rd]=a+b; break;
        case O::SUB: c.R[i.rd]=a-b; break;
        case O::AND: c.R[i.rd]=a&b; break;
        case O::ORR: c.R[i.rd]=a|b; break;
        case O::EOR: c.R[i.rd]=a^b; break;
        case O::BIC: c.R[i.rd]=a&~b; break;
        default: return Other;
        }
    }
    cycles=cost; result=Interpreter::Result::Normal; c.R[15]+=4;
    return path;
}
}
