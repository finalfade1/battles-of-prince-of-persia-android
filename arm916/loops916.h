#pragma once
#include "sequence914.h"
namespace arm916 {
using Op=armv4t::IrOp;
constexpr uint32_t enemy=0x01ffdf24, battle=0x02103f9c, status=0x02103fb8;
enum Kind : uint8_t { Add, AddI, And, Or, High, Clear, Compare, CompareI, Read, Indexed,
            Byte, Write, HalfStore, ByteNE, Zero, StatusTest, NE, Lower };
struct Step {
    Kind kind; uint8_t d,n; unsigned m; uint32_t expected=0;
    constexpr uint32_t encoding(uint32_t pc)const{
        unsigned regs=(d<<12)|(n<<16);
        switch(kind){
        case Add:return 0xe0800000|regs|m;
        case AddI:return 0xe2800000|regs|m;
        case And:return 0xe0000000|regs|m;
        case Or:return 0xe1800000|regs|m;
        case High:return 0xe3800601|regs;
        case Clear:return 0xe3c00102|regs;
        case Compare:return 0xe1500000|regs|m;
        case CompareI:return 0xe3500000|regs|m;
        case Read:return 0xe5900000|regs|m;
        case Indexed:return 0xe7900100|regs|m;
        case Byte:return 0xe5d00000|regs|m;
        case Write:return 0xe5800000|regs|m;
        case HalfStore:return 0xe1c000b0|regs;
        case ByteNE:return 0x15c00000|regs;
        case Zero:return 0xe3a00000|regs;
        case StatusTest:return 0xe2100902;
        case NE:case Lower:return arm914::branch(kind==NE?1:3,pc,m);
        }
        return 0;
    }
};
// The first load and every status read stay on the normal bus path.
// Each subsequent step validates its own instruction after all prior stores.
// Precompute only the expected encodings. Every instruction still fetches
// and checks the live word, including after stores and scheduler resumes.
template<unsigned Base, size_t N>
constexpr auto prepare(const Step (&steps)[N]){
    std::array<Step,N> result{};
    for(size_t i=0;i<N;++i){
        result[i]=steps[i];
        result[i].expected=steps[i].encoding(Base+4+4*i);
    }
    return result;
}
constexpr Step thinkPlan[]={
    {AddI,12,12,1},{And,10,10,6},{Or,10,10,14},{Write,0,13,0},{Write,10,13,4},
    {And,10,10,7},{Or,10,10,8},{Write,10,13,4},{And,10,10,9},{High,10,10,0},
    {Write,10,13,4},{Clear,10,10,0},{Write,10,13,4},{Write,10,2,4},{Write,0,13,0},
    {CompareI,0,12,4},{AddI,2,2,8},{Lower,0,0,enemy}
};
constexpr Step setupPlan[]={
    {Add,0,2,9},{HalfStore,4,6,0},{Write,0,11,0},{Write,14,5,0},{Zero,0,0,0},{Write,0,5,4}
};
constexpr Step transferPlan[]={
    {StatusTest,0,0,0},{NE,0,0,status},{Read,14,15,256},{Read,0,10,148},{Read,14,14,0},
    {Add,2,2,8},{Indexed,0,0,14},{Read,14,15,232},{Add,0,1,0},{Read,0,0,28},
    {Read,0,0,12},{Write,0,13,40},{Read,0,0,12},{Read,14,14,0},{Add,0,0,3},
    {Add,14,0,14},{Byte,0,12,0},{AddI,12,12,1},{CompareI,0,0,0},{ByteNE,0,14,0},
    {Compare,0,2,7},{NE,0,0,battle}
};
constexpr auto think=prepare<enemy>(thinkPlan);
constexpr auto setup=prepare<battle>(setupPlan);
constexpr auto transfer=prepare<status>(transferPlan);
struct Result {unsigned ops=0;Stop stop=Finished;bool taken=false;};
template<class Bus,class Before,class After>
inline Result run(armv4t::CPUState& c,Bus& bus,const Step* plan,unsigned length,
                  Before before,After after){
    Result out;
    auto& r=c.R;
    for(unsigned j=0;j<length;++j){
        const Step x=plan[j];
        const unsigned pc=r[15],n=x.n,d=x.d,m=x.m;
        unsigned addr=0,width=0;
        if(x.kind>=Read && x.kind<=ByteNE){
            width=x.kind==HalfStore?2:(x.kind==Byte || x.kind==ByteNE)?1:4;
            addr=(n==15?pc+8:r[n])+(x.kind==Indexed?r[m]<<2:m);
            if(addr&(width-1)){out.stop=Unaligned;break;}
        }
        out.stop=before(pc,x.expected);
        if(out.stop!=Finished)break;
        Op op=Op::ADD;
        auto path=arm912::Alu;
        r[15]+=4;
        switch(x.kind){
        case Add:r[d]=r[n]+r[m];break;
        case AddI:r[d]=r[n]+m;break;
        case And:op=Op::AND;r[d]=r[n]&r[m];break;
        case Or:op=Op::ORR;r[d]=r[n]|r[m];break;
        case High:op=Op::ORR;r[d]=r[n]|(1u<<20);break;
        case Clear:op=Op::BIC;r[d]=r[n]&0x7fffffffu;break;
        case Compare:case CompareI:
            op=Op::CMP;arm914::compare(c,r[n],x.kind==Compare?r[m]:m);break;
        case Zero:op=Op::MOV;r[d]=0;break;
        case StatusTest:
            op=Op::AND;r[0]&=0x8000;c.cpsr.n=false;c.cpsr.c=false;c.cpsr.z=!r[0];break;
        case Lower:case NE:
            op=Op::B;out.taken=x.kind==NE?!c.cpsr.z:!c.cpsr.c;
            if(out.taken)r[15]=m;
            path=out.taken?arm912::Branch:arm912::Skipped;break;
        case Read:case Indexed:case Byte:
            op=width==1?Op::LDRB:Op::LDR;path=arm912::Load;
            bus.access_cycles(addr,width,false);
            r[d]=width==1?bus.read8(addr):bus.read32(addr);break;
        case Write:case HalfStore:case ByteNE:
            op=width==1?Op::STRB:width==2?Op::STRH:Op::STR;
            if(width==1 && c.cpsr.z){path=arm912::Skipped;break;}
            path=arm912::Store;
            bus.access_cycles(addr,width,false);
            if(width==4)bus.write32(addr,r[d]);
            else if(width==2)bus.write16(addr,uint16_t(r[d]));
            else bus.write8(addr,uint8_t(r[d]));
            break;
        }
        ++out.ops;
        bool limit=after(pc,op,path);
        if(out.taken || out.ops==length)break;
        if(limit){out.stop=Limit;break;}
    }
    return out;
}
}
