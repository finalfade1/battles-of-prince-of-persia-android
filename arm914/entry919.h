#pragma once
#include "sequence914.h"
namespace arm919 {
using namespace armv4t;
using namespace arm914;
constexpr uint32_t load=0x02057374;
constexpr uint32_t words[]={0xe3a03000,0xe1a00003,0xe1a04003,0xe08c5281,0xe3a0c004};
// Stop before the literal load. Guard and retire each step independently.
template<unsigned I=0,class Before,class After>
inline Result entry(CPUState& c,Before& before,After& after){
    constexpr unsigned pc=load+4+I*4;
    constexpr unsigned dst=I==0?3:I==1?0:I==2?4:I==3?5:12;
    const auto stop=before(pc,words[I]);
    if(stop!=Done)return {I,false,stop};
    if constexpr(I==0)c.R[3]=0;
    if constexpr(I==1 || I==2)c.R[dst]=c.R[3];
    if constexpr(I==3)c.R[5]=c.R[12]+(c.R[1]<<5);
    if constexpr(I==4)c.R[12]=4;
    c.R[15]=pc+4;
    const bool limit=after(pc,I==3?IrOp::ADD:IrOp::MOV,dst);
    if constexpr(I==4)return {5,false,Done};
    else {
        if(limit)return {I+1,false,Deadline};
        return entry<I+1>(c,before,after);
    }
}
}
