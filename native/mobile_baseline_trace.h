#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

// Diagnostic only. No queue mutation or renderer policy dependencies.
inline bool nds_baseline_trace_enabled() noexcept {
    if (const char* s = std::getenv("NDS_PROFILE_ATTRIB"))
        return std::strcmp(s, "1") == 0;
#if defined(NDS_BASELINE_ATTRIB_DEFAULT) && NDS_BASELINE_ATTRIB_DEFAULT
    return true;
#else
    return false;
#endif
}
struct NdsBaselineTrace {
    static constexpr unsigned capacity=120;
    std::array<uint64_t,capacity> core{}, interval{}, present{}, drain{}, prefeed{};
    unsigned size=0, gaps=0, skips=0, recovering=0, active=0, audio_frames=0;
    uint64_t origin=0,last=0,window_start=0,underruns_start=0,extended_start=0;
    uint32_t queue_min=std::numeric_limits<uint32_t>::max(),queue_end=0,queue_target=0,quantum=0;
    uint64_t underruns_end=0,extended_end=0;
    uint64_t refill_id=0,refill_started=0;
    static double ms(uint64_t ticks,uint64_t freq) {return freq?double(ticks)*1000.0/freq:0;}
    void begin(uint64_t now,uint64_t u,uint64_t x) {
        origin=last=window_start=now;underruns_start=underruns_end=u;extended_start=extended_end=x;
    }
    void refill(FILE* out,uint64_t now,uint64_t frame,uint64_t freq,uint32_t q,uint32_t threshold) {
        if(refill_started) {
            std::fprintf(out,"[mobile-attrib-event] type=refill_superseded id=%llu frame=%llu elapsed_ms=%.3f\n",
                         (unsigned long long)refill_id,(unsigned long long)frame,ms(now-origin,freq));
        }
        ++refill_id;refill_started=now;
        std::fprintf(out,"[mobile-attrib-event] type=refill_begin id=%llu frame=%llu elapsed_ms=%.3f queued=%u threshold=%u\n",
                     (unsigned long long)refill_id,(unsigned long long)frame,ms(now-origin,freq),q,threshold);
    }
    void finish_refill(FILE* out,uint64_t now,uint64_t frame,uint64_t freq,uint32_t q,bool restarted,const char* reason="normal") {
        if(!refill_started)return;
        std::fprintf(out,"[mobile-attrib-event] type=%s id=%llu frame=%llu elapsed_ms=%.3f pause_ms=%.3f queued=%u reason=%s\n",
            restarted?"refill_restart":"refill_cancel",(unsigned long long)refill_id,(unsigned long long)frame,
            ms(now-origin,freq),ms(now-refill_started,freq),q,reason);
        refill_started=0;
    }
    bool observe(uint64_t now,uint64_t freq,uint64_t c,uint64_t p,uint64_t d,uint64_t f,
                 bool skip,bool playing,bool recovery,bool audio,uint32_t q,uint32_t target,uint32_t cb,
                 uint64_t underruns,uint64_t extended) {
        if(size==capacity||!freq)return true;
        uint64_t elapsed=now>=last?now-last:0;last=now;
        if(elapsed>freq/4)++gaps; // may include menus/lifecycle, NOT necessarily emulation
        core[size]=c;interval[size]=elapsed;present[size]=p;drain[size]=d;prefeed[size]=f;++size;
        skips+=skip;recovering+=recovery;active+=playing;
        if(audio){++audio_frames;queue_min=std::min(queue_min,q);queue_end=q;queue_target=target;quantum=cb;}
        underruns_end=underruns;extended_end=extended;
        return size==capacity||now-window_start>=freq;
    }
    static double p95(std::array<uint64_t,capacity> v,unsigned n,uint64_t freq) {
        if(!n)return 0;
        const unsigned index=(95u*n+99u)/100u-1u;
        std::nth_element(v.begin(),v.begin()+index,v.begin()+n);
        return ms(v[index],freq);
    }
    void write(FILE* out,uint64_t now,uint64_t frame,uint64_t freq,uint32_t rate)const {
        if(!size||!freq||!rate)return;
        const auto qms=[&](uint32_t q){return double(q)*1000/rate;};
        const bool counters_valid=underruns_end>=underruns_start&&extended_end>=extended_start;
        std::fprintf(out,"[mobile-attrib-context] end_frame=%llu frames=%u elapsed_ms=%.3f wall_window_ms=%.3f core_p95_ms=%.3f interval_p95_ms=%.3f present_p95_ms=%.3f postdraw_drain_p95_ms=%.3f prefeed_p95_ms=%.3f skipped=%u active_frames=%u recovery_frames=%u gap_frames=%u audio_frames=%u queue_end_ms=%.3f queue_min_endframe_ms=%.3f target_ms=%.3f callback_frames=%u counts_valid=%u underruns=%llu extended=%llu\n",
            (unsigned long long)frame,size,ms(now-origin,freq),ms(now-window_start,freq),
            p95(core,size,freq),p95(interval,size,freq),p95(present,size,freq),p95(drain,size,freq),p95(prefeed,size,freq),
            skips,active,recovering,gaps,audio_frames,audio_frames?qms(queue_end):0,audio_frames?qms(queue_min):0,
            audio_frames?qms(queue_target):0,quantum,unsigned(counters_valid),
            (unsigned long long)(counters_valid?underruns_end-underruns_start:0),
            (unsigned long long)(counters_valid?extended_end-extended_start:0));
    }
    void clear(uint64_t now) {
        size=gaps=skips=recovering=active=audio_frames=0;window_start=now;
        underruns_start=underruns_end;extended_start=extended_end;
        queue_min=std::numeric_limits<uint32_t>::max();queue_end=queue_target=quantum=0;
    }
};
