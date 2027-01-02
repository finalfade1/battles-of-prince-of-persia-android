#pragma once
#include "mobile_attribution.h"
#include "dispatch_timing.h"
#include "gpu2d.h"
#include "tier3.h"
#include "hot910.h"

namespace probe029 {
struct Snapshot : NdsCoreAttributionSnapshot {
    Tier3Stats stats{};
    uint64_t raster=0,wait=0;
    melonDS::Worker029 worker{};
    static Snapshot read(){
        Snapshot s;
        s.stats=tier3_stats();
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
    double t3;
    uint64_t insn,entries;
    unsigned quiet;
    double elapsed,runMs;
    unsigned runFrames;
    uint64_t think,battle,reads,busy,retries;
    uint64_t fast,miss,attempts,complete,ops,deadline,newFast,newMiss;
};
// Include fast frames in each active sequence. Adjacent segments can be
// joined by frame number across periodic reports. No clock calls per op.
struct Span917 {
    uint64_t first=0,last=0,frames=0,slow=0,ticks=0,peak=0,setup=0,transfer=0,think=0,reads=0,busy=0,limits=0;
    double start=0,end=0,t3=0;
};
struct Buffer {
    // Candidate activity only. The game does not expose a turn identifier.
    // Buffer frame records, including eight context frames after activity.
    struct Phase {
        uint64_t frame,insn,region,think,ordinary,ordinaryNs;
        double elapsed,ms,t3;
        bool quiet,active;
        arm914::Seq inner,outer,entry;
        arm910::Breakdown919 split;
    };
    std::array<Phase,64> phases{};
    unsigned nphase=0,context=0;
    void flushPhase(FILE* out){
        auto u=[](uint64_t v){return (unsigned long long)v;};
        for(unsigned i=0;i<nphase;++i){
            const auto& x=phases[i];const auto& a=x.inner;const auto& b=x.outer;
            const auto& e=x.entry;
            const auto special=a.ops+b.ops+e.ops;
            const auto normal=x.region>=special?x.region-special:0;
            std::fprintf(out,"[phase918] f=%llu elapsed_ms=%.3f emu_ms=%.3f t3_ms=%.4f quiet=%u active=%u t3_ops=%llu region573=%llu think_ops=%llu inner_ops=%llu outer_ops=%llu normal_ops=%llu inner_sample_ops=%llu inner_ns=%llu outer_sample_ops=%llu outer_ns=%llu normal_samples=%llu normal_ns=%llu inner_limit=%llu outer_limit=%llu outer_tries=%llu outer_complete=%llu outer_eq=%llu outer_changed=%llu outer_other=%llu",
                u(x.frame),x.elapsed,x.ms,x.t3,unsigned(x.quiet),unsigned(x.active),u(x.insn),u(x.region),u(x.think),
                u(a.ops),u(b.ops),u(normal),u(a.timedOps),u(a.ns),u(b.timedOps),u(b.ns),u(x.ordinary),u(x.ordinaryNs),
                u(a.stops[arm914::Deadline]),u(b.stops[arm914::Deadline]),u(b.attempts()),u(b.stops[arm914::Done]),
                u(b.match),u(b.stops[arm914::Changed]),u(b.attempts()-b.stops[arm914::Done]-b.stops[arm914::Changed]-b.stops[arm914::Deadline]));
            std::fprintf(out," entry_ops=%llu entry_tries=%llu entry_done=%llu entry_limit=%llu entry_changed=%llu entry_other=%llu entry_sample_ops=%llu entry_ns=%llu",
                u(e.ops),u(e.attempts()),u(e.stops[arm914::Done]),u(e.stops[arm914::Deadline]),u(e.stops[arm914::Changed]),
                u(e.attempts()-e.stops[arm914::Done]-e.stops[arm914::Deadline]-e.stops[arm914::Changed]),u(e.timedOps),u(e.ns));
            constexpr const char* names[]={"stack573","load573","branch573","rest573","adj570","adjdc","adjdd"};
            for(unsigned j=0;j<7;++j)
                if(x.split.samples[j])std::fprintf(out," %s_n=%llu %s_ns=%llu",names[j],u(x.split.samples[j]),names[j],u(x.split.ns[j]));
            std::fputc('\n',out);
        }
        nphase=0;
    }
    void observePhase(FILE* out,uint64_t frame,uint64_t insn,double ms,double t3,bool quiet){
        const auto& s=arm910::sampler;
        auto think=arm916::current[0].ops;
        const bool active=s.seq.attempts() || s.outer.attempts() || s.entry.attempts() || think;
        if(active)context=8;
        else if(context)--context;
        else return;
        uint64_t region=0;
        for(auto n:s.counts[1].path)region+=n;
        if(nphase==phases.size())flushPhase(out);
        phases[nphase++]={frame,insn,region,think,s.normalSamples,s.normalNs,elapsed,ms,t3,quiet,active,s.seq,s.outer,s.entry,s.split};
    }

    Span917 active[2]{};
    void finish(FILE* out,unsigned id,uint64_t hz){
        auto& a=active[id];
        if(!a.frames)return;
        auto u=[](uint64_t x){return (unsigned long long)x;};
        std::fprintf(out,"[span917] path=%s first=%llu last=%llu frames=%llu over25=%llu first_sample_ms=%.3f end_ms=%.3f emu_ms=%.3f peak_ms=%.3f frame_t3_ms=%.3f setup_ops=%llu transfer_ops=%llu think_ops=%llu reads=%llu busy=%llu limit=%llu\n",
            id?"battle":"think",u(a.first),u(a.last),u(a.frames),u(a.slow),a.start,a.end,
            a.ticks*1000./hz,a.peak*1000./hz,a.t3,u(a.setup),u(a.transfer),u(a.think),u(a.reads),u(a.busy),u(a.limits));
        a={};
    }
    uint64_t frequency=1;
    NdsCoreAttributionWindow bands{};
    arm910::Totals hot{};
    std::array<Row,64> slow{};
    unsigned used=0;
    uint64_t last=0,origin=0,runTicks=0,lastRecord=0;
    unsigned runFrames=0;
    double elapsed=0;
    void flush(FILE* out){
        flushPhase(out);
        for(unsigned i=0;i<used;++i){
            const auto& r=slow[i];
            std::fprintf(out,"[slow029] f=%llu emu=%.3f cpu=%.3f arm9_est=%.3f arm7_est=%.3f raster2_sum=%.3f wait2=%.3f wait3=%.3f work3=%.3f cpu3=%.3f jobs3=%u present=%.3f drain=%.3f q=%u recover=%u skips_total=%llu empty_total=%llu t3_arm9_ms=%.4f t3_insn=%llu t3_entries=%llu quiet=%u fast913=%llu fallback913=%llu tries914=%llu done914=%llu ops914=%llu deadline914=%llu fast915=%llu fallback915=%llu elapsed_ms=%.3f streak_frames=%u streak_emu_ms=%.3f think_ops=%llu battle_ops=%llu status_reads=%llu busy=%llu retries=%llu\n",
                (unsigned long long)r.id,r.emu,r.cpu,r.arm9,r.arm7,r.raster,r.wait2,r.wait3,
                r.work3,r.cpu3,r.jobs,r.present,r.drain,r.queue,r.recover,
                (unsigned long long)r.skips,(unsigned long long)r.empty,r.t3,(unsigned long long)r.insn,(unsigned long long)r.entries,r.quiet,(unsigned long long)r.fast,(unsigned long long)r.miss,(unsigned long long)r.attempts,(unsigned long long)r.complete,(unsigned long long)r.ops,(unsigned long long)r.deadline,(unsigned long long)r.newFast,(unsigned long long)r.newMiss,
                r.elapsed,r.runFrames,r.runMs,(unsigned long long)r.think,(unsigned long long)r.battle,
                (unsigned long long)r.reads,(unsigned long long)r.busy,(unsigned long long)r.retries);
        }
        used=0;
    }
    void record(FILE* out,const Snapshot& a,const Snapshot& b,uint64_t frame,uint64_t ticks,
                uint64_t hz,uint64_t present,uint64_t drain,uint64_t skips,uint64_t empty,
                unsigned queue,bool recovery,uint64_t now,bool quiet=false){
        bands.observe(a,b,ticks,hz);
        constexpr auto tier=NDS_EMU_TIER3_ARM9;
        const auto delta=[](uint64_t x,uint64_t y){return y>=x?y-x:0ull;};
        const auto insn=delta(a.stats.instructions[0],b.stats.instructions[0]);
        const auto entries=delta(a.stats.entries[0],b.stats.entries[0]);
        const double t3=delta(a.emu.ticks[tier],b.emu.ticks[tier])*nds_dispatch_timing_ns_per_tick()/1e6;
        uint64_t fast=0,miss=0,newFast=0,newMiss=0;
        if(ticks>hz/40) for(unsigned i=0;i<arm912::regions;++i){
            const auto& c=arm910::sampler.counts[i];
            for(unsigned j=0;j<arm912::Outside;++j){
                (j<arm912::Other?fast:miss)+=c.path[j];
                if(i>=arm915::first)(j<arm912::Other?newFast:newMiss)+=c.path[j];
            }
        }
        frequency=hz;
        if(lastRecord && (now<lastRecord || delta(lastRecord,now)>ticks+hz/2)){
            context=0;finish(out,0,hz);finish(out,1,hz);
            runFrames=0;runTicks=0;
        }
        lastRecord=now;
        elapsed=delta(origin,now)*1000./hz;
        for(unsigned id=0;id<2;++id){
            auto& a=active[id];
            const auto& q=arm916::current;
            if(!(id?(q[1].attempts()||q[2].attempts()||q[2].reads):q[0].attempts())){
                finish(out,id,hz);continue;
            }
            if(!a.frames){a.first=frame;a.start=elapsed;}
            a.last=frame;a.end=elapsed;++a.frames;a.slow+=ticks>hz/40;
            a.ticks+=ticks;if(ticks>a.peak)a.peak=ticks;a.t3+=t3;
            if(id){
                a.setup+=q[1].ops;a.transfer+=q[2].ops;
                a.reads+=q[2].reads;a.busy+=q[2].busy;
                a.limits+=q[1].ends[arm916::Limit]+q[2].ends[arm916::Limit];
            }else{a.think+=q[0].ops;a.limits+=q[0].ends[arm916::Limit];}
        }
        uint64_t think=0,battle=0,reads=0,busy=0,retries=0;
        if(ticks>hz/40){
            ++runFrames;runTicks+=ticks;
            auto& loops=arm916::current;
            think=loops[0].ops;battle=loops[1].ops+loops[2].ops;
            reads=loops[2].reads;busy=loops[2].busy;retries=loops[2].repeat;
        }else{runFrames=0;runTicks=0;}
        observePhase(out,frame,insn,ticks*1000./hz,t3,quiet);
        const auto seq=arm910::sampler.seq;
        hot.push(ticks>hz/20?2u:ticks>hz*32/1000?3u:ticks>hz/40?1u:0u,insn,entries,t3,quiet);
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
                present*1000./hz,drain*1000./hz,unsigned(b.worker.jobs-a.worker.jobs),queue,unsigned(recovery),t3,insn,entries,unsigned(quiet),elapsed,runTicks*1000./hz,runFrames,think,battle,reads,busy,retries,fast,miss,seq.attempts(),seq.stops[arm914::Done],seq.ops,seq.stops[arm914::Deadline],newFast,newMiss};
        }
        if(now-last>=hz){flush(out);last=now;}
    }
    void flush_pending(FILE* out,uint64_t frame){
        finish(out,0,frequency);finish(out,1,frequency);
        flush(out);
        std::fprintf(out,"[clock916] end_frame=%llu elapsed_ms=%.3f\n",(unsigned long long)frame,elapsed);
        hot.report(out,frame);
    }
    void report(FILE* out,uint64_t frame,uint64_t hz){
        flush_pending(out,frame);
        bands.write(out,frame,hz,nds_dispatch_timing_ns_per_tick());
        bands.clear();
    }
};
}
