#pragma once
#include "hot910.h"
#include "interpreter.h"
#include <chrono>
namespace arm914 {
using namespace armv4t;
constexpr uint32_t start=0x020573c4;
constexpr uint32_t movShift(unsigned type){
    return 0xe1a00000u | (14u<<12) | (22u<<7) | (type<<5) | 14u;
}
constexpr uint32_t addImm(unsigned reg,unsigned n){
    return 0xe2800000u | (reg<<16) | (reg<<12) | n;
}
constexpr uint32_t branch(unsigned cond,unsigned from,unsigned to){
    return (cond<<28) | 0x0a000000u | (((to-from-8u)>>2)&0xffffffu);
}
// Encoding guards for the live ARM instructions. No guest data is cached.
constexpr uint32_t expected(unsigned index){
    switch(index){
    case 0:return movShift(0);
    case 1:return movShift(1);
    case 2:return 0xe1500000u | (14u<<16) | 1u;
    case 3:return branch(0,start+16,start+40);
    case 4:return addImm(7,1);
    case 5:return 0xe3500000u | (7u<<16) | 4u;
    case 6:return addImm(6,8);
    case 7:return branch(3,start+32,start);
    default:return 0;
    }
}
inline void compare(CPUState& c,uint32_t a,uint32_t b){
    uint32_t d=a-b;
    c.cpsr.n=d>>31;c.cpsr.z=d==0;c.cpsr.c=a>=b;c.cpsr.v=((a^b)&(a^d))>>31;
}
struct Result {unsigned n=0; bool taken=false; Stop stop=Done;};
template<class Before,class After>
inline Result run(CPUState& c,Before before,After after){
    Result result;
    for(unsigned j=0;j<8;++j){
        const auto pc=start+4+j*4;
        auto reason=before(pc,expected(j));
        if(reason!=Done){result.stop=reason;break;}
        auto op=IrOp::MOV;
        switch(j){
        case 0:c.R[14]<<=22;break;
        case 1:c.R[14]>>=22;break;
        case 2:op=IrOp::CMP;compare(c,c.R[14],c.R[1]);break;
        case 3:op=IrOp::B;result.taken=c.cpsr.z;break;
        case 4:op=IrOp::ADD;++c.R[7];break;
        case 5:op=IrOp::CMP;compare(c,c.R[7],4);break;
        case 6:op=IrOp::ADD;c.R[6]+=8;break;
        case 7:op=IrOp::B;result.taken=!c.cpsr.c;break;
        }
        c.R[15]=result.taken?(j==3?start+40:start):pc+4;
        ++result.n;
        auto path=op!=IrOp::B?arm912::Alu:result.taken?arm912::Branch:arm912::Skipped;
        bool poll=after(pc,op,path);
        if(result.taken || j==7)break;
        if(poll){result.stop=Deadline;break;}
    }
    return result;
}
template<class Before,class After>
inline Result measured(CPUState& c,Before before,After after){
    using Clock=std::chrono::steady_clock;
    auto& q=arm910::sampler.seq;
    const bool timed=(++arm910::sampler.serial%1021u)==0;
    auto a=timed?Clock::now():Clock::time_point{};
    auto result=run(c,before,after);
    if(timed){
        q.ns+=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-a).count();
        ++q.timed;q.timedOps+=result.n;
    }
    ++q.stops[result.stop]; q.ops+=result.n;
    if(result.stop==Done && result.n==4)++q.match;
    return result;
}
}
