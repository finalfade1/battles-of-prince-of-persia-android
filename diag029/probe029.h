#pragma once
#include "mobile_attribution.h"
#include "dispatch_timing.h"
#include "gpu2d.h"

namespace probe029 {
struct Snapshot : NdsCoreAttributionSnapshot {
    uint64_t raster=0,wait=0;
    melonDS::Worker029 worker{};
    static Snapshot read(){
        Snapshot s;
        nds_emu_profile(&s.emu);
        nds_gpu2d_snapshot029(s.fence2d_ns,s.raster,s.wait);
        s.fence3d=melonDS::NdsScanlineWaitSnapshot();
        s.worker=melonDS::Worker029::read();
        s.cpu_valid=nds_attrib_thread_cpu(s.cpu_ns);
        return s;
    }
};
struct Row {
    uint64_t id,skips,empty;
    double emu,cpu,arm9,arm7,raster,wait2,wait3,work3,cpu3,present,drain;
    unsigned jobs,queue,recover;
};
struct Buffer {
    NdsCoreAttributionWindow bands{};
    std::array<Row,64> slow{};
    unsigned used=0;
    uint64_t last=0;
    void flush(FILE* out){
        for(unsigned i=0;i<used;++i){
            const auto& r=slow[i];
            std::fprintf(out,"[slow029] f=%llu emu=%.3f cpu=%.3f arm9_est=%.3f arm7_est=%.3f raster2_sum=%.3f wait2=%.3f wait3=%.3f work3=%.3f cpu3=%.3f jobs3=%u present=%.3f drain=%.3f q=%u recover=%u skips_total=%llu empty_total=%llu\n",
                (unsigned long long)r.id,r.emu,r.cpu,r.arm9,r.arm7,r.raster,r.wait2,r.wait3,
                r.work3,r.cpu3,r.jobs,r.present,r.drain,r.queue,r.recover,
                (unsigned long long)r.skips,(unsigned long long)r.empty);
        }
        used=0;
    }
    void record(FILE* out,const Snapshot& a,const Snapshot& b,uint64_t frame,uint64_t ticks,
                uint64_t hz,uint64_t present,uint64_t drain,uint64_t skips,uint64_t empty,
                unsigned queue,bool recovery,uint64_t now){
        bands.observe(a,b,ticks,hz);
        if(ticks>hz/40){
            NdsCoreAttributionGroup g{};
            const bool ok=g.observe(a,b,ticks);
            const double t=nds_dispatch_timing_ns_per_tick();
            auto arm=[&](unsigned exec,unsigned tier){
                return ok?g.bucket_ms(exec,t)+g.bucket_ms(tier,t):NAN;
            };
            auto ms=[](uint64_t x,uint64_t y){return y>=x?(y-x)/1e6:NAN;};
            if(used==slow.size())flush(out);
            slow[used++]={frame,skips,empty,ticks*1000./hz,g.cpu_frames?g.cpu_ns/1e6:NAN,
                arm(NDS_EMU_EXEC_ARM9,NDS_EMU_TIER3_ARM9),arm(NDS_EMU_EXEC_ARM7,NDS_EMU_TIER3_ARM7),
                ms(a.raster,b.raster),ms(a.wait,b.wait),ok?(g.fence3d_ns+g.done3d_ns)/1e6:NAN,
                ms(a.worker.wall,b.worker.wall),ms(a.worker.cpu,b.worker.cpu),
                present*1000./hz,drain*1000./hz,unsigned(b.worker.jobs-a.worker.jobs),queue,unsigned(recovery)};
        }
        if(now-last>=hz){flush(out);last=now;}
    }
    void report(FILE* out,uint64_t frame,uint64_t hz){
        flush(out);
        bands.write(out,frame,hz,nds_dispatch_timing_ns_per_tick());
        bands.clear();
    }
};
}
