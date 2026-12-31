#pragma once
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <time.h>
#include "emu_profile.h"
#include "../vendor/melonds/NdsScanlineWaitTelemetry.h"

// Read a per-thread CPU clock, not process CPU and not the renderer worker.
// Failure is explicit; never treat an unsupported clock as a zero-cost CPU.
inline bool nds_attrib_thread_cpu(uint64_t& ns) noexcept {
#if defined(CLOCK_THREAD_CPUTIME_ID)
    timespec t{};
    if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)==0 && t.tv_sec>=0 && t.tv_nsec>=0){
        ns=uint64_t(t.tv_sec)*1000000000ull+uint64_t(t.tv_nsec);
        return true;
    }
#endif
    ns=0;return false;
}
struct NdsCoreAttributionSnapshot {
    NdsEmuProfile emu{};
    uint64_t cpu_ns=0, fence2d_ns=0;
    melonDS::NdsScanlineWaitCounters fence3d{};
    bool cpu_valid=false;
};
struct NdsCoreAttributionGroup {
    unsigned frames=0, valid=0,cpu_frames=0,rejected=0;
    uint64_t wall_ticks=0,peak_wall_ticks=0,cpu_ns=0,cpu_wall_ticks=0;
    uint64_t rounds=0,sampled=0,gxstall=0,reads=0,fence2d_ns=0,fence3d_ns=0,fence3d_paths=0,done3d_ns=0,done3d_paths=0;
    std::array<uint64_t,NDS_EMU_BUCKET_COUNT> ticks{};
    bool observe(const NdsCoreAttributionSnapshot& a,const NdsCoreAttributionSnapshot& b,
                 uint64_t wall) noexcept {
        ++frames;wall_ticks+=wall;peak_wall_ticks=std::max(peak_wall_ticks,wall);
        if(a.cpu_valid&&b.cpu_valid&&b.cpu_ns>=a.cpu_ns){
            ++cpu_frames;cpu_ns+=b.cpu_ns-a.cpu_ns;cpu_wall_ticks+=wall;
        }
        // Counters can reset on lifecycle transitions. Reject the entire
        // interval rather than mixing new totals and pre-reset history.
        if(b.emu.rounds<a.emu.rounds||b.emu.sampled_rounds<a.emu.sampled_rounds||
           b.emu.gxstall_rounds<a.emu.gxstall_rounds||b.emu.reads<a.emu.reads||
           b.fence2d_ns<a.fence2d_ns||b.fence3d.elapsed_ns<a.fence3d.elapsed_ns||
           b.fence3d.paths<a.fence3d.paths||b.fence3d.done_paths<a.fence3d.done_paths||b.fence3d.done_ns<a.fence3d.done_ns){++rejected;return false;}
        const uint64_t dr=b.emu.rounds-a.emu.rounds,ds=b.emu.sampled_rounds-a.emu.sampled_rounds;
        if(ds>dr||b.emu.gxstall_rounds-a.emu.gxstall_rounds>dr){++rejected;return false;}
        for(unsigned i=0;i<NDS_EMU_BUCKET_COUNT;++i)
            if(b.emu.ticks[i]<a.emu.ticks[i]||b.emu.entries[i]<a.emu.entries[i]){++rejected;return false;}
        ++valid;rounds+=dr;sampled+=ds;gxstall+=b.emu.gxstall_rounds-a.emu.gxstall_rounds;
        reads+=b.emu.reads-a.emu.reads;fence2d_ns+=b.fence2d_ns-a.fence2d_ns;
        fence3d_ns+=b.fence3d.elapsed_ns-a.fence3d.elapsed_ns;fence3d_paths+=b.fence3d.paths-a.fence3d.paths;
        done3d_ns+=b.fence3d.done_ns-a.fence3d.done_ns;done3d_paths+=b.fence3d.done_paths-a.fence3d.done_paths;
        for(unsigned i=0;i<NDS_EMU_BUCKET_COUNT;++i)ticks[i]+=b.emu.ticks[i]-a.emu.ticks[i];
        return true;
    }
    bool sampled_valid(double ns_per_tick)const noexcept {
        return valid&&sampled&&sampled<=rounds&&std::isfinite(ns_per_tick)&&ns_per_tick>0;
    }
    double bucket_ms(unsigned i,double ns_per_tick)const noexcept {
        if(i>=NDS_EMU_BUCKET_COUNT||!valid||!std::isfinite(ns_per_tick)||ns_per_tick<=0)return NAN;
        const bool exact=nds_emu_bucket_is_exact(static_cast<NdsEmuBucket>(i));
        if(!exact&&!sampled_valid(ns_per_tick))return NAN;
        const double scale=exact?1.0:double(rounds)/sampled;
        // Existing profiler already removed clock overhead; do not subtract twice.
        return double(ticks[i])*ns_per_tick*scale/1e6/valid;
    }
    void write(FILE* out,const char* label,uint64_t end_frame,uint64_t frequency,double ns_per_tick)const {
        if(!frames||!frequency)return;
        const auto mean=[&](uint64_t v,unsigned n){return n?double(v)*1000.0/frequency/n:NAN;};
        double sum=0;
        for(unsigned i=0;i<NDS_EMU_BUCKET_COUNT;++i)sum+=bucket_ms(i,ns_per_tick);
        const double wall=mean(wall_ticks,frames);
        const bool full=valid==frames&&sampled_valid(ns_per_tick);
        const double cpu=cpu_frames?double(cpu_ns)/1e6/cpu_frames:NAN;
        const double noncpu=cpu_frames?mean(cpu_wall_ticks,cpu_frames)-cpu:NAN;
        std::fprintf(out,"[mobile-attrib] end_frame=%llu band=%s frames=%u valid=%u rejected=%u cpu_frames=%u sampled_valid=%u wall_avg_ms=%.3f wall_peak_ms=%.3f cpu_avg_ms=%.3f noncpu_avg_ms=%.3f rounds=%llu sampled=%llu gxstall_rounds=%llu reads=%llu attributed_ms=%.3f residual_ms=%.3f fence2d_help_wait_ms=%.3f fence3d_path_ms=%.3f fence3d_paths=%llu render_done3d_ms=%.3f render_done3d_paths=%llu",
            (unsigned long long)end_frame,label,frames,valid,rejected,cpu_frames,unsigned(sampled_valid(ns_per_tick)),wall,mean(peak_wall_ticks,1),cpu,noncpu,
            (unsigned long long)rounds,(unsigned long long)sampled,(unsigned long long)gxstall,(unsigned long long)reads,
            sum,full?wall-sum:NAN,valid?double(fence2d_ns)/1e6/valid:NAN,valid?double(fence3d_ns)/1e6/valid:NAN,
            (unsigned long long)fence3d_paths,valid?double(done3d_ns)/1e6/valid:NAN,(unsigned long long)done3d_paths);
        for(unsigned i=0;i<NDS_EMU_BUCKET_COUNT;++i)
            std::fprintf(out," %s_ms=%.3f",nds_emu_bucket_name(static_cast<NdsEmuBucket>(i)),bucket_ms(i,ns_per_tick));
        std::fputc('\n',out);
    }
};
struct NdsCoreAttributionWindow {
    std::array<NdsCoreAttributionGroup,3> groups{};
    void observe(const NdsCoreAttributionSnapshot& a,const NdsCoreAttributionSnapshot& b,uint64_t wall,uint64_t freq){
        if(!freq)return;
        const unsigned band=wall>freq/40?2:wall>freq/60?1:0;
        groups[band].observe(a,b,wall);
    }
    void write(FILE* out,uint64_t frame,uint64_t freq,double ns_per_tick)const {
        constexpr const char* names[]={"under_budget","over_budget","over_25ms"};
        for(unsigned i=0;i<3;++i)groups[i].write(out,names[i],frame,freq,ns_per_tick);
    }
    void clear()noexcept{groups={};}
};
