#pragma once
// Generic, opt-in measurement only. No queue writes, rendering policy or state changes.
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include "nds040_identity.h"

inline bool nds040_enabled() noexcept {
    if (const char* v=std::getenv("NDS_AB040")) return std::strcmp(v,"1")==0;
#if defined(NDS_AB040_DEFAULT) && NDS_AB040_DEFAULT
    return true;
#else
    return false;
#endif
}

struct Nds040Measure {
    struct Sample {uint64_t core,present,drain,interval;unsigned flags;};
    static constexpr unsigned capacity=120;
    std::array<Sample,capacity> samples{};
    uint64_t freq=0,origin=0,last=0,window_start=0,last_frame=0;
    uint64_t u0=0,u1=0,x0=0,x1=0,seq=0;
    uint64_t synthetic0=0,synthetic1=0,governor0=0,governor1=0;
    uint32_t qmin=UINT32_MAX,qend=0,target=0,quantum=0;
    unsigned n=0;
    bool valid=true;
    uint64_t us(uint64_t t) const {
        if(!freq)return 0;
        // Long double prevents overflow of tick*1e6; input is monotonic tick duration.
        const long double x=(static_cast<long double>(t)*1000000.0L)/freq;
        return x>=UINT64_MAX?UINT64_MAX:static_cast<uint64_t>(x+0.5L);
    }
    void begin(FILE* out,uint64_t now,uint64_t frequency,uint32_t rate,uint64_t underruns,uint64_t extended,const char* driver) {
        freq=frequency;origin=last=window_start=now;u0=u1=underruns;x0=x1=extended;
        std::fprintf(out,"[nds040-session] schema=1 variant=%s pair=%s renderer=%s driver=%s rate=%u clock=%llu underruns=%llu extended=%llu\n",
            NDS040_VARIANT,NDS040_PAIR,NDS040_RENDERER,driver?driver:"none",rate,
            (unsigned long long)freq,(unsigned long long)u0,(unsigned long long)x0);
    }
    void flush(FILE* out) {
        if(!n)return;
        // One line per window (at most 120 samples), not one write per frame.
        std::string data;data.reserve(n*48);
        for(unsigned i=0;i<n;i++){
            char b[136];const auto& s=samples[i];
            int len=std::snprintf(b,sizeof(b),"%s%llu:%llu:%llu:%llu:%u",i?",":"",
               (unsigned long long)s.core,(unsigned long long)s.present,
               (unsigned long long)s.drain,(unsigned long long)s.interval,s.flags);
            if(len<=0||static_cast<size_t>(len)>=sizeof(b)){valid=false;break;}
            data.append(b,static_cast<size_t>(len));
        }
        std::fprintf(out,"[nds040-window] seq=%llu first=%llu last=%llu start_us=%llu end_us=%llu n=%u valid=%u underruns0=%llu underruns1=%llu extended0=%llu extended1=%llu synthetic0=%llu synthetic1=%llu governor0=%llu governor1=%llu queue_min=%u queue_end=%u target=%u quantum=%u samples=%s\n",
            (unsigned long long)seq,(unsigned long long)(last_frame-n+1),(unsigned long long)last_frame,
            (unsigned long long)us(window_start-origin),(unsigned long long)us(last-origin),n,unsigned(valid),
            (unsigned long long)u0,(unsigned long long)u1,(unsigned long long)x0,(unsigned long long)x1,
            (unsigned long long)synthetic0,(unsigned long long)synthetic1,
            (unsigned long long)governor0,(unsigned long long)governor1,
            qmin==UINT32_MAX?0:qmin,qend,target,quantum,data.c_str());
        n=0;++seq;window_start=last;u0=u1;x0=x1;synthetic0=synthetic1;governor0=governor1;
        qmin=UINT32_MAX;qend=target=quantum=0;valid=true;
    }
    void observe(FILE* out,uint64_t now,uint64_t frame,uint64_t core,uint64_t present,uint64_t drain,
                 bool skip,bool playing,bool recovering,bool turbo,bool audio,uint32_t q,uint32_t t,uint32_t cb,
                 uint64_t u,uint64_t x,uint64_t synthetic,uint64_t governor) {
        if(!freq)return;
        if(n>=capacity)flush(out);
        if(now<last||frame!=last_frame+1||u<u1||x<x1||synthetic<synthetic1||governor<governor1)
            valid=false;
        const unsigned flags=(skip?1u:0u)|(playing?2u:0u)|(recovering?4u:0u)|(turbo?8u:0u)|(audio?16u:0u);
        samples[n++]={us(core),us(present),us(drain),us(now>=last?now-last:0),flags};
        if(audio){qmin=std::min(qmin,q);qend=q;target=t;quantum=cb;}
        last=now>=last?now:last;last_frame=frame;u1=u;x1=x;synthetic1=synthetic;governor1=governor;
        if(n>=capacity||last-window_start>=freq)flush(out);
    }
    void end(FILE* out,uint64_t frame,uint64_t underruns,uint64_t extended) {
        flush(out);
        std::fprintf(out,"[nds040-end] frames=%llu windows=%llu underruns=%llu extended=%llu tail_underruns=%llu tail_extended=%llu valid=%u\n",
           (unsigned long long)frame,(unsigned long long)seq,(unsigned long long)underruns,(unsigned long long)extended,
           (unsigned long long)(underruns>=u1?underruns-u1:0),(unsigned long long)(extended>=x1?extended-x1:0),
           unsigned(freq&&frame==last_frame&&underruns>=u1&&extended>=x1));
    }
};
