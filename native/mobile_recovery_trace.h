#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <limits>

// Main-thread diagnostic only. Times use the caller's monotonic ticks.
// Fixed storage and no allocation or clock calls during observation.
struct NdsRecoverySample {
    uint64_t interval=0, core=0, pre_present=0, present=0, drain=0, work=0;
    uint32_t queue_before=0, queue_after=0;
    uint64_t underruns=0;
    bool skipped=false, playing=false, recovering=false, refill=false, restarted=false;
    bool audio_valid=false;
};
struct NdsRecoveryTrace {
    static constexpr unsigned Capacity=120;
    std::array<NdsRecoverySample,Capacity> rows{};
    unsigned count=0;
    bool full() const noexcept {return count==Capacity;}
    bool add(NdsRecoverySample s) noexcept {
        if(full()) return false;
        rows[count++]=s;
        return true;
    }
    void clear() noexcept {count=0;}
    struct Stats {
        uint64_t sum=0,p95=0,peak=0;
    };
    Stats stats(uint64_t NdsRecoverySample::*field) const noexcept {
        std::array<uint64_t,Capacity> sorted{};
        Stats s{};
        for(unsigned i=0;i<count;++i){sorted[i]=rows[i].*field;s.sum+=sorted[i];}
        if(count){std::sort(sorted.begin(),sorted.begin()+count);s.peak=sorted[count-1];s.p95=sorted[(count*95+99)/100-1];}
        return s;
    }
    static uint64_t residual(const NdsRecoverySample& s) noexcept {
        uint64_t r=s.work;
        for(auto v:{s.core,s.pre_present,s.present,s.drain}) r=v>r?0:r-v;
        return r;
    }
    // One bounded log line per window, not a per-frame I/O operation.
    void write(FILE* out,uint64_t frequency,uint32_t audio_rate,
               uint64_t last_frame,uint64_t span_ticks) const {
        if(!count||!frequency||!audio_rate)return;
        const auto ms=[&](uint64_t t){return double(t)*1000.0/frequency;};
        const auto c=stats(&NdsRecoverySample::core), p=stats(&NdsRecoverySample::present);
        const auto d=stats(&NdsRecoverySample::drain), i=stats(&NdsRecoverySample::interval);
        unsigned skip=0,fast_skip=0,rec=0,paused=0,refill=0,restart=0,over=0,gaps=0,valid=0;
        uint64_t underruns=0,pre=0,other=0;uint32_t minq=std::numeric_limits<uint32_t>::max(),lastq=0;
        for(unsigned n=0;n<count;++n){
            const auto& r=rows[n];
            skip+=r.skipped;fast_skip+=r.skipped&&r.core<frequency*14/1000;
            over+=r.interval>frequency/60;gaps+=r.interval>frequency/4;
            pre+=r.pre_present;other+=residual(r);
            if(r.audio_valid){++valid;rec+=r.recovering;paused+=!r.playing;refill+=r.refill;restart+=r.restarted;
                underruns+=r.underruns;minq=std::min(minq,std::min(r.queue_before,r.queue_after));lastq=r.queue_after;}
        }
        std::fprintf(out,"[mobile-recovery] end_frame=%llu frames=%u span_ms=%.2f core_avg=%.2f core_p95=%.2f core_peak=%.2f pre_avg=%.2f present_avg=%.2f present_p95=%.2f drain_avg=%.2f drain_p95=%.2f residual_avg=%.2f interval_p95=%.2f interval_peak=%.2f over_budget=%u gaps=%u draws=%u skipped=%u fast_skips=%u audio_valid=%u queue_min_ms=%.2f queue_end_ms=%.2f underruns=%llu refill=%u restarted=%u recovery_frames=%u paused_frames=%u\n",
            static_cast<unsigned long long>(last_frame),count,ms(span_ticks),ms(c.sum)/count,ms(c.p95),ms(c.peak),ms(pre)/count,ms(p.sum)/count,ms(p.p95),ms(d.sum)/count,ms(d.p95),ms(other)/count,ms(i.p95),ms(i.peak),over,gaps,count-skip,skip,fast_skip,valid,
            valid?double(minq)*1000/audio_rate:0.0,valid?double(lastq)*1000/audio_rate:0.0,
            static_cast<unsigned long long>(underruns),refill,restart,rec,paused);
    }
};
