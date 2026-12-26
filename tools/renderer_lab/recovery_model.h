#pragma once
#include "mobile_audio.h"
#include "mobile_recovery_policy.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <numeric>
#include <sstream>
#include <vector>

namespace recovery033 {
constexpr uint32_t Rate=32728, Produced=547, Capacity=65536;
constexpr uint64_t Period=(uint64_t(Produced)*1000000+Rate/2)/Rate;
constexpr unsigned Pre=30, Heavy=90, Post=90, Total=Pre+Heavy+Post;
enum Policy {Legacy, Cadence, Display, Both};
constexpr const char* Names[]={"027-policy","cadence-only","display-only","cadence+display"};
struct Scenario {
    uint32_t quantum=1024;
    uint64_t draw_us=1800;
    bool jitter=false;
    uint32_t offset=0;
};
struct Sample {
    uint64_t core=0,interval=0,pause_us=0,missing=0,underruns=0,pace=0;
    uint32_t queue_min=Capacity,queue_end=0;
    bool skipped=false,playing=false,refill=false,restart=false,recovering=false;
};
struct Replay {
    explicit Replay(Policy p,Scenario s):policy(Rate),mode(p),cfg(s) {
        policy.set_quantum(cfg.quantum);
        queued=policy.steady_frames();initial=queued;
        next=std::max<uint64_t>(1,pull_interval()/2+cfg.offset);
        floor=policy.steady_frames();
    }
    BpopMobileAudioPolicy policy;
    NdsRecoveryCandidate candidate;
    Policy mode;
    Scenario cfg;
    uint64_t now=0,next=0,underruns=0,missing=0,consumed=0,produced=0,requested=0;
    uint32_t queued=0,initial=0,floor=0;
    unsigned callbacks=0,skip_streak=0,max_skip=0;
    bool playing=true,recovering=false,overflow=false;
    uint64_t pull_interval() {
        uint64_t normal=(uint64_t(cfg.quantum)*1000000+Rate/2)/Rate;
        // Zero-sum paired jitter: no systematic rate change.
        int64_t delta=cfg.jitter?int64_t(normal/8)*(callbacks%2?1:-1):0;
        return uint64_t(int64_t(normal)+delta);
    }
    void advance(uint64_t us,Sample& s) {
        uint64_t end=now+us;
        if(!playing) s.pause_us+=us;
        while(playing&&next<=end) {
            uint32_t take=std::min(queued,cfg.quantum);
            consumed+=take;requested+=cfg.quantum;queued-=take;
            if(take<cfg.quantum){++underruns;missing+=cfg.quantum-take;}
            s.queue_min=std::min(s.queue_min,queued);
            ++callbacks;next+=pull_interval();
        }
        now=end;
    }
    Sample step(uint64_t core) {
        Sample s{};s.core=core;s.queue_min=queued;
        const uint64_t begin=now,u0=underruns,m0=missing;
        advance(core,s);
        if(queued>Capacity-Produced){overflow=true;return s;}
        queued+=Produced;produced+=Produced;
        if(policy.observe_underruns(underruns)){
            playing=false;recovering=true;s.refill=true;
            floor=policy.restart_frames();
        }
        const bool legacy=policy.skip_present(queued,playing||recovering,core<14000);
        s.skipped=(mode==Display||mode==Both)?candidate.skip(legacy,playing,recovering,queued,cfg.quantum,core,cfg.draw_us,Period):legacy;
        if(s.skipped){++skip_streak;max_skip=std::max(max_skip,skip_streak);}else skip_streak=0;
        advance(s.skipped?100:cfg.draw_us,s);
        const uint64_t before=now;
        advance(100,s);
        const uint32_t steady=policy.steady_frames();
        floor=floor>steady+300?floor-300:steady;
        if(playing){
            uint32_t high=floor;
            if(mode==Cadence||mode==Both){
                high=NdsRecoveryCandidate::high_water(floor,cfg.quantum,Capacity);
                // Synthetic 1 ms polling approximates the existing frontend
                // drain loop, but pacing waits also stop at the low-water mark.
                const uint64_t deadline=begin+Period;
                while(now<deadline&&NdsRecoveryCandidate::cadence_allowed(queued,steady,cfg.quantum))
                    advance(std::min<uint64_t>(1000,deadline-now),s);
            }
            while(queued>high)advance(1000,s);
        }
        s.pace=now-before;
        s.recovering=recovering;
        if(!playing&&queued>=policy.restart_frames()){
            playing=true;recovering=false;next=now+pull_interval();s.restart=true;
            floor=policy.restart_frames();
        }
        s.playing=playing;s.queue_end=queued;s.underruns=underruns-u0;s.missing=missing-m0;
        s.interval=now-begin;
        return s;
    }
    bool valid()const{return !overflow&&max_skip<=2&&queued<=Capacity&&initial+produced==consumed+queued&&requested==consumed+missing;}
};
struct Aggregate {
    uint64_t missing=0,underruns=0,pause=0,elapsed=0;
    unsigned skips=0,fast=0,refills=0,restarts=0,frames=0,late=0;
    uint32_t minq=Capacity,maxq=0;
    uint64_t interval_p95=0,interval_peak=0,settle=0;
    unsigned settle_frame=0;
};
struct Result { std::array<Aggregate,3> phase{};bool valid=false,end_active=false;unsigned max_skip=0; };
inline unsigned phase_at(unsigned i){return i<Pre?0:i<Pre+Heavy?1:2;}
inline Result run(const std::vector<uint64_t>& core,Policy policy,Scenario cfg) {
    Replay replay(policy,cfg);Result r;
    std::array<std::vector<uint64_t>,3> intervals;
    unsigned stable=0;uint64_t heavy_end=0;
    for(unsigned i=0;i<core.size();++i){
        unsigned p=phase_at(i);auto& a=r.phase[p];
        auto s=replay.step(core[i]);
        a.frames++;a.elapsed+=s.interval;a.missing+=s.missing;a.underruns+=s.underruns;a.pause+=s.pause_us;
        a.skips+=s.skipped;a.fast+=s.skipped&&s.core+cfg.draw_us<=Period;
        a.refills+=s.refill;a.restarts+=s.restart;
        a.minq=std::min(a.minq,s.queue_min);a.maxq=std::max(a.maxq,s.queue_end);
        a.late+=s.interval>Period+2000;intervals[p].push_back(s.interval);
        if(i+1==Pre+Heavy)heavy_end=replay.now;
        if(p==2){
            if(s.playing&&!s.recovering&&!s.skipped&&!s.underruns&&s.core+cfg.draw_us<=Period)++stable;else stable=0;
            if(stable==6&&!a.settle_frame){a.settle_frame=i+1-Pre-Heavy;a.settle=replay.now-heavy_end;}
        }
    }
    for(unsigned p=0;p<3;++p){
        auto& v=intervals[p];std::sort(v.begin(),v.end());
        if(!v.empty()){r.phase[p].interval_p95=v[(v.size()*95+99)/100-1];r.phase[p].interval_peak=v.back();}
    }
    r.max_skip=replay.max_skip;r.valid=replay.valid();r.end_active=replay.playing&&!replay.recovering;
    return r;
}
inline std::vector<uint64_t> fixed(unsigned load,bool sustained){
    std::vector<uint64_t> core;core.reserve(Total);
    for(unsigned i=0;i<Total;++i){
        uint64_t us=5500+(i%5)*500;
        if(phase_at(i)==1){
            constexpr uint64_t costs[]={13000,23000,38000,55000};
            us=costs[load]+(i%7)*1000;
            if(i%17==0)us+=25000;
        }
        if(sustained&&phase_at(i)==2&&i<Pre+Heavy+30)us+=15000;
        core.push_back(us);
    }
    return core;
}
inline bool self_test(){
    for(Policy p:{Legacy,Cadence,Display,Both}){
        for(uint32_t q:{1024u,2048u,4096u,8192u}){
            Replay r(p,{q,1800,true,0});
            for(unsigned i=0;i<400;++i)r.step(5000);
            if(!r.valid()||r.underruns||!r.playing)return false;
            for(unsigned i=0;i<240;++i)r.step(65000);
            if(!r.underruns)return false;
            for(unsigned i=0;i<400;++i)r.step(5000);
            if(!r.valid()||!r.playing||r.recovering)return false;
        }
    }
    return true;
}
inline void row(std::ostringstream& out, const char* context, Policy p,const Result& r){
    const auto& pre=r.phase[0];const auto& heavy=r.phase[1];const auto& post=r.phase[2];
    out<<"policy | "<<context<<" | "<<Names[p]
       <<" | steady_p95_ms="<<pre.interval_p95/1000.0<<" steady_max_end_queue_ms="<<pre.maxq*1000.0/Rate
       <<" | burst_underruns="<<heavy.underruns<<" burst_missing="<<heavy.missing<<" burst_skips="<<heavy.skips
       <<" | post_underruns="<<post.underruns<<" post_missing="<<post.missing<<" post_skips="<<post.skips<<" fast_skips="<<post.fast
       <<" post_paused_ms="<<post.pause/1000.0<<" post_p95_ms="<<post.interval_p95/1000.0
       <<" post_late="<<post.late<<" post_min_queue_ms="<<post.minq*1000.0/Rate
       <<" post_max_end_queue_ms="<<post.maxq*1000.0/Rate
       <<" total_refills="<<pre.refills+heavy.refills+post.refills
       <<" total_restarts="<<pre.restarts+heavy.restarts+post.restarts
       <<" settle_frame="<<post.settle_frame<<" settle_ms="<<post.settle/1000.0
       <<" max_skip="<<r.max_skip<<" end_active="<<r.end_active<<" valid="<<r.valid<<"\n";
}
inline bool matrix(std::ostringstream& out){
    struct Totals{uint64_t missing=0,under=0,postmissing=0,postunder=0,pause=0,postskip=0,fast=0,late=0,settle=0,steady=0;
        unsigned cases=0,extra_missing=0,extra_post_missing=0,extra_pause=0,extra_skip=0,unsettled=0;};
    std::array<std::array<Totals,4>,5> all{};
    for(unsigned load=0;load<4;++load)for(bool sustained:{false,true})
    for(uint32_t q:{1024u,2048u,4096u,8192u})for(uint64_t draw:{1800ull,5000ull})
    for(bool jitter:{false,true}){
        Scenario cfg{q,draw,jitter,0};auto workload=fixed(load,sustained);
        auto base=run(workload,Legacy,cfg);
        uint64_t bm=0;for(const auto& a:base.phase)bm+=a.missing;
        for(Policy p:{Legacy,Cadence,Display,Both}){
            auto r=p==Legacy?base:run(workload,p,cfg);if(!r.valid)return false;
            for(unsigned group:{0u,q==1024?1u:q==2048?2u:q==4096?3u:4u}){
            auto& t=all[group][p];++t.cases;uint64_t missing=0;
            for(const auto& a:r.phase){missing+=a.missing;t.under+=a.underruns;}
            t.missing+=missing;const auto& post=r.phase[2];
            t.postmissing+=post.missing;t.postunder+=post.underruns;t.pause+=post.pause;
            t.postskip+=post.skips;t.fast+=post.fast;t.late+=post.late;t.steady+=r.phase[0].interval_p95;
            t.settle+=post.settle;t.unsettled+=!post.settle_frame;
            t.extra_missing+=missing>bm;t.extra_post_missing+=post.missing>base.phase[2].missing;
            t.extra_pause+=post.pause>base.phase[2].pause;t.extra_skip+=post.skips>base.phase[2].skips;
            }
        }
    }
    for(unsigned group=0;group<5;++group)for(Policy p:{Legacy,Cadence,Display,Both}){
        const auto& t=all[group][p];
        out<<"matrix | quantum="<<(group?std::to_string(512u<<group):"all")<<" | "<<Names[p]<<" cases="<<t.cases<<" total_missing="<<t.missing<<" total_underruns="<<t.under
           <<" post_missing="<<t.postmissing<<" post_underruns="<<t.postunder<<" post_pause_ms="<<t.pause/1000.0
           <<" post_skips="<<t.postskip<<" fast_skips="<<t.fast<<" post_late="<<t.late
           <<" mean_steady_p95_ms="<<t.steady/1000.0/t.cases
           <<" mean_settle_ms="<<t.settle/1000.0/std::max(1u,t.cases-t.unsettled)
           <<" unsettled="<<t.unsettled<<" cases_more_missing="<<t.extra_missing
           <<" cases_more_post_missing="<<t.extra_post_missing<<" cases_more_post_pause="<<t.extra_pause
           <<" cases_more_post_skips="<<t.extra_skip<<"\n";
    }
    return true;
}
}
