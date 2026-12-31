#pragma once
#include "runtime_arm.h"
#include "state.h"
namespace arm910 {
// Only use published bus windows. Never reuse a prior mapping, opcode,
// generation or validity check. Width and alignment follow tier3_run.
inline bool written(uint32_t addr, unsigned width, bool& direct) {
    direct=false;
    if(g_nds_active==NDS_ARM9 && !g_runtime_deep_trace &&
       (width==2 || width==4) && !(addr & (width-1))) {
        uint32_t off=0;
        const auto *w=nds_busf_classify(addr,&off);
        if(w && w->data && w->written && off+width<=w->mask+1u){
            direct=true;
            const auto *p=w->written+off;
            return p[0] && p[1] && (width==2 || (p[2] && p[3]));
        }
    }
    return bus_range_has_write_provenance(addr,width);
}
inline uint32_t cycles(uint32_t pc) {
    const bool thumb=(g_cpu.cpsr & CPSR_T_BIT)!=0;
    return nds_code_numc(pc,NDS_ARM9_CODE_K(pc,thumb));
}
}
