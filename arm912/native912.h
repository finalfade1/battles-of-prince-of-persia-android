#pragma once
#include "interpreter.h"
#include "hot910.h"
namespace arm912 {
using namespace armv4t;
// Called only for the six sampled ARM9 regions. Use the current decoded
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
    if(i.op==O::MUL || i.op==O::MLA){
        if(i.rd==15 || i.rm==15 || i.rs==15 || i.rn==15) return Pc;
        const bool accumulate=i.op==O::MLA;
        cost=instr_cycle_base(i.op)+mul_wait_cycles(c.R[i.rs],true,accumulate);
        uint32_t v=c.R[i.rm]*c.R[i.rs]+(accumulate?c.R[i.rn]:0u);
        c.R[i.rd]=v;
        if(i.set_flags){c.cpsr.n=v>>31;c.cpsr.z=v==0;}
        path=Multiply;
    } else if(i.op==O::LDR || i.op==O::LDRB || i.op==O::LDRH || i.op==O::LDRSH ||
              i.op==O::STR || i.op==O::STRB || i.op==O::STRH){
        const auto& m=i.mem;
        if(i.rd==15) return Pc;
        if(!m.pre_indexed || m.writeback) return Address;
        uint32_t offset=m.imm_offset;
        if(m.by_register){
            const auto& s=m.reg_offset;
            if(s.rm==15 || s.by_register || s.type!=ShiftType::LSL || s.imm_or_rs>=32) return Address;
            offset=c.R[s.rm]<<s.imm_or_rs;
        }
        uint32_t a=m.rn==15?i.pc+8:c.R[m.rn];
        a=m.add?a+offset:a-offset;
        unsigned width=(i.op==O::LDR || i.op==O::STR)?4:
                       (i.op==O::LDRB || i.op==O::STRB)?1:2;
        if(a&(width-1)) return Alignment;
        // Validate before touching the bus. Preserve every device read and
        // write, including repeated status checks and their timing.
        bool store=i.op==O::STR || i.op==O::STRB || i.op==O::STRH;
        cost=(store?1:2)+bus.access_cycles(a,width,false);
        if(store){
            uint32_t value=c.R[i.rd];
            if(width==4) bus.write32(a,value);
            else if(width==2) bus.write16(a,uint16_t(value));
            else bus.write8(a,uint8_t(value));
            path=Store;
        }else{
            uint32_t value=width==4?bus.read32(a):width==2?bus.read16(a):bus.read8(a);
            if(i.op==O::LDRSH && (value&0x8000)) value|=0xffff0000u;
            c.R[i.rd]=value;
            path=Load;
        }
    } else {
        switch(i.op) {
        case O::CMP: case O::MOV: case O::ADD: case O::SUB:
        case O::AND: case O::ORR: case O::EOR: case O::BIC: break;
        default: return Other;
        }
        if(i.op!=O::CMP && i.set_flags &&
           !(i.op==O::AND && i.op2.kind==Op2::Kind::Imm)) return Flags;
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
        case O::AND:
            c.R[i.rd]=a&b;
            if(i.set_flags){
                c.cpsr.n=(a&b)>>31; c.cpsr.z=(a&b)==0;
                if(i.op2.imm_carry_out!=2) c.cpsr.c=i.op2.imm_carry_out!=0;
            }
            break;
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
