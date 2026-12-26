#include "mobile_attribution.h"
#include "NdsScanlineFence.h"
#include <cassert>
#include <cstring>
#include <thread>
#include <chrono>
#include <iostream>
int main(){
    NdsCoreAttributionWindow w;
    NdsCoreAttributionSnapshot a{},b{};
    b.emu.rounds=3100;b.emu.sampled_rounds=100;
    b.emu.ticks[NDS_EMU_EXEC_ARM9]=200000;
    b.emu.ticks[NDS_EMU_GEOM]=2000000;
    b.emu.gxstall_rounds=100;
    b.fence2d_ns=1000000;b.fence3d={2,3000000};
    a.cpu_valid=b.cpu_valid=true;b.cpu_ns=10000000;
    w.observe(a,b,20000,1000000);
    auto& g=w.groups[1];
    assert(g.frames==1&&g.valid==1&&g.sampled==100);
    assert(std::abs(g.bucket_ms(NDS_EMU_EXEC_ARM9,1.0)-6.2)<1e-10);
    assert(std::abs(g.bucket_ms(NDS_EMU_GEOM,1.0)-2.0)<1e-10);
    assert(g.cpu_ns==10000000&&g.fence3d_ns==3000000);
    // Different sampling density: scale the group's combined raw ticks, not
    // its individual frame estimates or cumulative totals.
    NdsCoreAttributionSnapshot c=b;
    c.emu.rounds+=100;c.emu.sampled_rounds+=10;
    c.emu.ticks[NDS_EMU_EXEC_ARM9]+=100000;c.emu.ticks[NDS_EMU_GEOM]+=1000000;
    c.cpu_ns+=18000000;w.observe(b,c,24000,1000000);
    assert(g.frames==2&&g.valid==2&&g.rounds==3200&&g.sampled==110);
    assert(std::abs(g.bucket_ms(NDS_EMU_EXEC_ARM9,1.0)-(300000.0*3200/110/1e6/2))<1e-9);
    assert(std::abs(g.bucket_ms(NDS_EMU_GEOM,1.0)-1.5)<1e-10);
    w.observe(c,a,30000,1000000);
    assert(w.groups[2].rejected==1&&w.groups[2].valid==0);
    b.emu.sampled_rounds=0;w.observe(a,b,12000,1000000);
    assert(std::isnan(w.groups[0].bucket_ms(NDS_EMU_EXEC_ARM9,1.0)));
    assert(w.groups[0].bucket_ms(NDS_EMU_GEOM,1.0)==2.0);
    FILE* f=std::tmpfile();assert(f);w.write(f,60,1000000,1.0);std::rewind(f);
    char line[4096];unsigned count=0;
    while(std::fgets(line,sizeof line,f)){++count;assert(std::strstr(line,"end_frame=60")&&std::strstr(line,"fence3d_path_ms="));}
    assert(count==3);std::fclose(f);w.clear();assert(w.groups[1].frames==0);
    uint64_t t0=0,t1=0;
    bool valid=nds_attrib_thread_cpu(t0);bool valid2=nds_attrib_thread_cpu(t1);
    assert(!valid||!valid2||t1>=t0);
    melonDS::NdsScanlineFence fence;
    melonDS::NdsScanlineWaitEnable(true);
    auto initial=melonDS::NdsScanlineWaitSnapshot();
    fence.Wait(192);assert(melonDS::NdsScanlineWaitSnapshot().paths==initial.paths);
    fence.Reset();
    bool producer_saw_pending=false;
    std::thread producer([&]{
        const auto limit=std::chrono::steady_clock::now()+std::chrono::seconds(2);
        while(!fence.LabPendingCount()&&std::chrono::steady_clock::now()<limit)
            std::this_thread::yield();
        producer_saw_pending=fence.LabPendingCount()!=0;
        fence.Publish(192);
    });
    fence.Wait(100);producer.join();assert(producer_saw_pending);
    auto end=melonDS::NdsScanlineWaitSnapshot();
    assert(end.paths==initial.paths+1&&end.elapsed_ns>initial.elapsed_ns);
    fence.Wait(90);assert(melonDS::NdsScanlineWaitSnapshot().paths==end.paths);
    melonDS::NdsScanlineWaitEnable(false);fence.Reset();
    std::thread disabled([&]{std::this_thread::sleep_for(std::chrono::milliseconds(3));fence.Publish(192);});
    fence.Wait(100);disabled.join();
    assert(melonDS::NdsScanlineWaitSnapshot().paths==end.paths);
    std::cout<<"PASS: grouped sampled/exact estimates, rejection, disabled sampling, thread CPU clock, real fence-path timing and disabled/ready fast paths\n";
}
