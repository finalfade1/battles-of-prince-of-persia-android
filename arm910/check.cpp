#define main timing_checks
#include "code_cycles_fold_test.cpp"
#undef main
#include "fast910.h"
#include <cassert>
#include <chrono>
#include <random>
int main(){
    if(timing_checks())return 1;
    g_nds_active=NDS_ARM9;
    g_runtime_deep_trace=0;
    bus_init();
    std::mt19937 rand(210);
    unsigned checks=0;
    for(auto c:kCases){
        apply_case(c);
        bus_fast_refresh();
        for(unsigned width:{2u,4u}){
            set_thumb(width==2);
            for(unsigned base:{0u,0x02000000u,0x02c00000u,0x03000000u,0x03800000u}){
                for(unsigned i=0;i<4096;i++){
                    unsigned addr=base+((rand()&65535u)&~(width-1));
                    uint32_t off=0;
                    auto *w=nds_busf_classify(addr,&off);
                    if(!w||!w->data) continue;
                    for(unsigned j=0;j<width;j++)w->written[off+j]=(rand()%4)?255:0;
                    bool fast=false;
                    const auto expected=bus_range_has_write_provenance(addr,width);
                    assert(arm910::written(addr,width,fast)==expected && fast);
                    assert(arm910::cycles(addr)==runtime_code_cycles(addr));
                    ++checks;
                }
            }
        }
    }
    bool direct=true;
    for(unsigned a:{0x02000001u,0x02000fffu,0x04000000u}){
        assert(arm910::written(a,4,direct)==bus_range_has_write_provenance(a,4) && !direct);
    }
    for(unsigned mode:{0u,1u}){
        g_runtime_deep_trace=mode;
        g_nds_active=mode?NDS_ARM9:NDS_ARM7;
        assert(arm910::written(0x02000000,4,direct)==bus_range_has_write_provenance(0x02000000,4) && !direct);
    }
    assert(checks>90000);
    printf("%u mapped ARM and Thumb checks passed\n",checks);
    g_nds_active=NDS_ARM9;g_runtime_deep_trace=0;
    for(unsigned j=0;j<4096;j++)g_busf_main.written[j]=1;
    for(int trial=0;trial<6;trial++){
        auto start=std::chrono::steady_clock::now();
        unsigned sum=0;
        for(unsigned i=0;i<2000000;i++){
            unsigned addr=0x02000000u+((i*4)&4095);
            sum+=trial%2 ? arm910::written(addr,4,direct) : bus_range_has_write_provenance(addr,4);
        }
        assert(sum==2000000);
        printf("%s check ns %.2f\n",trial%2?"mapped":"original",std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count()/sum);
    }
}
