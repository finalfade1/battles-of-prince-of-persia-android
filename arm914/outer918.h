#pragma once
#include "sequence914.h"
namespace arm918 {
using namespace armv4t;
using namespace arm914;
constexpr uint32_t load=0x02057398;
constexpr uint32_t words[]={
  0xe1a0e60e,0xe1520b2e,0x028dd004,0x03a00000,0x08bd40f0,
  0x012fff1e,0xe2800008,0xe2833001,0xe1a07004,0xe1a06005
};
static_assert(load+4*(std::size(words)+1)==arm914::start);
// The initial load executes normally. An equal comparison leaves all
// stack and return work to the interpreter. Otherwise EQ never executes.
template<class Before,class After>
inline Result outer(CPUState& c,Before before,After after){
    Result out;
    for(unsigned j=0;j<std::size(words);++j){
        const uint32_t pc=load+4+j*4;
        out.stop=before(pc,words[j]);
        if(out.stop!=Done)break;
        IrOp op=IrOp::MOV;
        auto path=arm912::Alu;
        switch(j){
        case 0:c.R[14]<<=12;break;
        case 1:op=IrOp::CMP;compare(c,c.R[2],c.R[14]>>22);break;
        case 2:op=IrOp::ADD;path=arm912::Skipped;break;
        case 3:path=arm912::Skipped;break;
        case 4:op=IrOp::LDM;path=arm912::Skipped;break;
        case 5:op=IrOp::BX;path=arm912::Skipped;break;
        case 6:op=IrOp::ADD;c.R[0]+=8;break;
        case 7:op=IrOp::ADD;++c.R[3];break;
        case 8:c.R[7]=c.R[4];break;
        case 9:c.R[6]=c.R[5];break;
        }
        c.R[15]=pc+4;++out.n;
        const bool limit=after(pc,op,path);
        if(j==1 && c.cpsr.z)break;
        if(limit && j+1<std::size(words)){out.stop=Deadline;break;}
    }
    return out;
}
}
