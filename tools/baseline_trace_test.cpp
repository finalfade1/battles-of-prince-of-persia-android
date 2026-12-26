#include "mobile_baseline_trace.h"
#include "mobile_attribution.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <string>
int main(){
    constexpr uint64_t freq=1000000;
    NdsBaselineTrace t; t.begin(1000000,5,300);
    assert(!t.observe(1010000,freq,7000,500,1200,100,false,true,false,true,6000,8192,1024,5,300));
    assert(!t.observe(1035000,freq,22000,600,200,150,true,false,true,true,547,12288,1024,6,400));
    assert(t.observe(2010000,freq,10000,500,200,200,false,true,false,true,10000,12288,1024,6,420));
    assert(t.gaps==1&&t.skips==1&&t.recovering==1&&t.queue_min==547&&t.active==2);
    assert(t.p95(t.core,t.size,freq)==22.0);
    FILE* f=std::tmpfile(); assert(f);
    t.write(f,2010000,3,freq,32728);
    t.refill(f,2100000,4,freq,547,6144);
    t.finish_refill(f,2300000,10,freq,6500,true);
    t.refill(f,2400000,11,freq,547,6144);
    t.refill(f,2450000,12,freq,547,6144);
    t.finish_refill(f,2500000,13,freq,0,false,"state_epoch");
    std::rewind(f);char line[4096];std::string result;
    while(std::fgets(line,sizeof line,f))result+=line;
    std::fclose(f);
    assert(result.find("core_p95_ms=22.000")!=std::string::npos);
    assert(result.find("underruns=1 extended=120")!=std::string::npos);
    assert(result.find("type=refill_restart id=1 frame=10 elapsed_ms=1300.000 pause_ms=200.000")!=std::string::npos);
    assert(result.find("type=refill_superseded id=2")!=std::string::npos);
    assert(result.find("type=refill_cancel id=3")!=std::string::npos&&result.find("reason=state_epoch")!=std::string::npos);
    t.clear(2010000); assert(t.size==0 && t.underruns_start==6 && t.extended_start==420);
    t.observe(2020000,freq,5000,500,200,100,false,true,false,true,10000,12288,1024,0,0);
    f=std::tmpfile();t.write(f,2020000,4,freq,32728);std::rewind(f);assert(std::fgets(line,sizeof line,f));
    assert(std::strstr(line,"counts_valid=0 underruns=0 extended=0"));std::fclose(f);
    t.clear(2020000);
    for(unsigned i=0;i<t.capacity;++i)assert(t.observe(2020001+i,freq,10,2,3,4,false,true,false,true,10,20,1024,0,0)==(i+1==t.capacity));
    assert(t.size==t.capacity);
    NdsCoreAttributionWindow w;NdsCoreAttributionSnapshot a{},b{};
    b.emu.rounds=3100;b.emu.sampled_rounds=100;b.emu.ticks[NDS_EMU_EXEC_ARM9]=200000;
    b.emu.ticks[NDS_EMU_GEOM]=2000000;
    b.fence2d_ns=1000000;b.fence3d={2,3000000,1,2000000};
    a.cpu_valid=b.cpu_valid=true;b.cpu_ns=10000000;
    w.observe(a,b,20000,freq);auto& g=w.groups[1];
    assert(g.valid==1&&g.sampled==100&&g.done3d_ns==2000000&&g.done3d_paths==1);
    assert(std::abs(g.bucket_ms(NDS_EMU_EXEC_ARM9,1.0)-6.2)<1e-10);
    assert(std::abs(g.bucket_ms(NDS_EMU_GEOM,1.0)-2.0)<1e-10);
    auto c=b;c.fence3d.done_ns=0;w.observe(b,c,22000,freq);assert(g.rejected==1);
    b.emu.sampled_rounds=0;w.observe(a,b,12000,freq);assert(std::isnan(w.groups[0].bucket_ms(NDS_EMU_EXEC_ARM9,1.0)));
    uint64_t cpu0=0,cpu1=0;bool valid=nds_attrib_thread_cpu(cpu0);bool valid2=nds_attrib_thread_cpu(cpu1);assert(!valid||!valid2||cpu1>=cpu0);
    std::cout<<"PASS: frame windows, p95, counters, queue minima, refill restart/cancel/supersede, capacity, attribution math, wait counters, CPU clock\n";
}
