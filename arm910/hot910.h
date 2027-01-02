#pragma once
#include "metrics916.h"
#include "profile915.h"
#include <array>
#include <cstdint>
#include <cstdio>
namespace arm914 {
enum Stop : unsigned { Done, Deadline, Hook, Takeover, Mapping, Changed, Guard, Mode, Reasons };
struct Seq {
    uint64_t stops[Reasons]{},ops=0,ns=0,timed=0,timedOps=0,match=0;
    uint64_t attempts()const{uint64_t n=0;for(auto v:stops)n+=v;return n;}
    void add(const Seq& q){
        for(unsigned j=0;j<Reasons;++j)stops[j]+=q.stops[j];
        ops+=q.ops;ns+=q.ns;timed+=q.timed;timedOps+=q.timedOps;match+=q.match;
    }
};
}
namespace arm912 {
enum Path : uint8_t { Alu, Load, Branch, Skipped, Store, Multiply, Other, Pc, Address, Shift, Flags, Trace, Thumb, Alignment, Outside };
inline constexpr uint32_t bases[]={0x02057000,0x02057300,0x01ffdc00,0x01ffdd00,0x02103f00,0x02104000,0x01ffdb00,0x02056e00,0x02056f00,0x01ffdf00};
inline constexpr unsigned regions=sizeof(bases)/sizeof(*bases);
static_assert(regions==arm915::first+arm915::count);
inline unsigned region(uint32_t pc){
    switch(pc>>8){
    case 0x020570:return 0;
    case 0x020573:return 1;
    case 0x01ffdc:return 2;
    case 0x01ffdd:return 3;
    case 0x02103f:return 4;
    case 0x021040:return 5;
    case 0x01ffdb:return 6;
    case 0x02056e:return 7;
    case 0x02056f:return 8;
    case 0x01ffdf:return 9;
    default:return regions;
    }
}
struct Counts {
    uint64_t path[Outside]{};
    void add(const Counts& other){
        for(unsigned j=0;j<Outside;++j) path[j]+=other.path[j];
    }
};
}
namespace arm910 {
// The interpreter and frame collector share the scheduler thread. No code
// bytes, registers or memory contents go into the runtime log.
struct Sample { uint32_t pc; bool thumb, mapped; unsigned op; arm912::Path route; };
// Use the existing jittered instruction sample. Bucket 0 is stack I/O,
// 1 ordinary loads, 2 branches, 3 other 573 work, 4-6 nearby routines.
struct Breakdown919 {
    uint64_t samples[7]{},ns[7]{};
    void add(unsigned area,unsigned pc,uint64_t elapsed){
        unsigned i;
        if(area==1){
            switch(pc&255u){
            case 0x6c:case 0xfc:case 0xac:i=0;break;
            case 0x74:case 0x8c:case 0x98:case 0xc4:i=1;break;
            case 0x90:case 0xb0:case 0xd4:case 0xe4:case 0xf0:i=2;break;
            default:i=3;
            }
        }else i=area==0?4:area==2?5:6;
        ++samples[i];ns[i]+=elapsed;
    }
};
struct Sampler {
    arm914::Seq entry{};
    Breakdown919 split{};
    unsigned serial919=0;
    arm914::Seq outer{};
    unsigned serial918=0;
    uint64_t normalSamples=0,normalNs=0;
    arm914::Seq seq{};
    arm915::Profile profile[arm915::count]{};
    unsigned serial=0;
    arm912::Counts counts[arm912::regions]{};
    unsigned next=1009,seed=12347,count=0,lost=0;
    std::array<Sample,1024> data{};
    void take(uint32_t pc,bool thumb,bool mapped,unsigned op=0,arm912::Path route=arm912::Outside){
        if(count<data.size()) data[count++]={pc,thumb,mapped,op,route};
        else ++lost;
        seed=seed*1664525u+1013904223u;
        next=1024u+(seed>>21);
    }
};
inline Sampler sampler;
struct Hist {
    arm916::Metrics loops[3]{};
    arm914::Seq seq{};
    arm915::Profile profile[arm915::count]{};
    unsigned frames=0,quietFrames=0;
    uint64_t quietInsn=0,quietOps=0;
    double quietMs=0;
    struct Bin {uint32_t id=0,n=0,example=0;};
    std::array<Bin,1024> bins{};
    unsigned samples=0,mapped=0,lost=0,collisions=0;
    uint64_t instructions=0,entries=0;
    double ms=0;
    arm912::Counts counts[arm912::regions]{};
    struct Site {unsigned pc=0,hits=0,op=0; arm912::Path route=arm912::Outside;};
    // Per halfword, with separate lists so short fallback tails stay visible.
    Site sites[2][128*arm912::regions]{};
    void detail(FILE* out,uint64_t frame,const char* band){
        using namespace arm912;
        static const char* names[]={"alu","load","branch","cond_skip","store","multiply","other","pc_operand","address","shift","flags","trace","thumb","alignment"};
        Counts total{};
        for(unsigned i=0;i<regions;++i){
            const auto& c=counts[i];
            uint64_t ok=0,miss=0;
            for(unsigned j=0;j<Outside;++j) (j<Other?ok:miss)+=c.path[j];
            if(!ok && !miss) continue;
            total.add(c);
            if(i>=arm915::first)profile[i-arm915::first].report(out,frame,band,bases[i]);
            std::fprintf(out,"[arm913] end_frame=%llu band=%s region=%08x fast=%llu fallback=%llu",
                (unsigned long long)frame,band,bases[i],(unsigned long long)ok,(unsigned long long)miss);
            for(unsigned j=0;j<Outside;++j) if(c.path[j])
                std::fprintf(out," %s=%llu",names[j],(unsigned long long)c.path[j]);
            Site best{};
            for(unsigned j=i*128;j<(i+1)*128;++j) if(sites[1][j].hits>best.hits) best=sites[1][j];
            if(best.hits) std::fprintf(out," fallback_pc=%08x hits=%u last_op=%u last_path=%s",
                best.pc,best.hits,best.op,names[best.route]);
            std::fputc('\n',out);
        }
        uint64_t fast=0,ref=0;
        for(unsigned j=0;j<Outside;++j) (j<Other?fast:ref)+=total.path[j];
        std::fprintf(out,"[arm912] end_frame=%llu band=%s fast=%llu fallback=%llu",
            (unsigned long long)frame,band,(unsigned long long)fast,(unsigned long long)ref);
        for(unsigned j=0;j<Outside;++j) std::fprintf(out," %s=%llu",names[j],(unsigned long long)total.path[j]);
        for(auto& list:sites){
            Site best[4]{};
            for(auto s:list) if(s.hits) for(auto& k:best) if(s.hits>k.hits){auto tmp=k;k=s;s=tmp;}
            for(auto s:best) if(s.hits) std::fprintf(out," pc=%08x samples=%u last_op=%u last_path=%s",s.pc,s.hits,s.op,names[s.route]);
        }
        std::fputc('\n',out);
    }
    void add(const Sample& s){
        if(s.route!=arm912::Outside && arm912::region(s.pc)<arm912::regions){
            auto& k=sites[s.route>=arm912::Other][arm912::region(s.pc)*128+((s.pc&255)>>1)];
            k={s.pc,k.hits+1,s.op,s.route};
        }
        ++samples; mapped+=s.mapped;
        const uint32_t id=(s.pc & ~255u)|uint32_t(s.thumb);
        unsigned pos=((id ^ (id>>8))*2654435761u)>>22;
        for(unsigned j=0;j<8;j++){
            auto& b=bins[(pos+j)&1023];
            if(!b.n || b.id==id){
                if(!b.n){b.id=id;b.example=s.pc;}
                ++b.n;return;
            }
        }
        ++collisions;
    }
    void report(FILE* out,uint64_t frame,const char* band){
        if(!frames&&!instructions&&!samples&&!lost)return;
        Bin top[4]{};
        for(auto b:bins)if(b.n)for(auto& k:top)if(b.n>k.n){auto old=k;k=b;b=old;}
        std::fprintf(out,"[arm910] end_frame=%llu band=%s t3_ms=%.3f insn=%llu entries=%llu samples=%u direct=%u lost=%u collisions=%u",
            (unsigned long long)frame,band,ms,(unsigned long long)instructions,
            (unsigned long long)entries,samples,mapped,lost,collisions);
        for(auto b:top)if(b.n)std::fprintf(out," region=%08x/%c hits=%u example_pc=%08x",
            unsigned(b.id & ~255u),(b.id&1)?'T':'A',b.n,unsigned(b.example));
        std::fputc('\n',out);
        Bin outside[4]{};
        unsigned outsideHits=0;
        for(auto b:bins)if(b.n && arm912::region(b.id)==arm912::regions){
            outsideHits+=b.n;
            for(auto& k:outside)if(b.n>k.n){auto old=k;k=b;b=old;}
        }
        using namespace arm914;
        auto u=[](uint64_t x){return (unsigned long long)x;};
        std::fprintf(out,"[seq914] end_frame=%llu band=%s frames=%u attempts=%llu complete=%llu match=%llu seq_ops=%llu deadline=%llu hook=%llu takeover=%llu mapping=%llu changed=%llu guard=%llu mode=%llu timed=%llu timed_ops=%llu sampled_ns=%llu quiet_frames=%u quiet_t3_ms=%.3f quiet_insn=%llu quiet_ops=%llu\n",
            u(frame),band,frames,u(seq.attempts()),u(seq.stops[Done]),u(seq.match),u(seq.ops),
            u(seq.stops[Deadline]),u(seq.stops[Hook]),u(seq.stops[Takeover]),u(seq.stops[Mapping]),
            u(seq.stops[Changed]),u(seq.stops[Guard]),u(seq.stops[Mode]),u(seq.timed),u(seq.timedOps),
            u(seq.ns),quietFrames,quietMs,u(quietInsn),u(quietOps));
        std::fprintf(out,"[outside914] end_frame=%llu band=%s outside_samples=%u lost=%u collisions=%u",u(frame),band,outsideHits,lost,collisions);
        for(auto b:outside)if(b.n)std::fprintf(out," region=%08x/%c hits=%u example_pc=%08x",
            unsigned(b.id&~255u),(b.id&1)?'T':'A',b.n,unsigned(b.example));
        std::fputc('\n',out);
        for(unsigned i=0;i<3;++i)loops[i].report(out,frame,band,i);
        detail(out,frame,band);
        *this={};
    }
};
struct Totals {
    Hist normal{},slow{},severe{},moderate{};
    void push(unsigned band,uint64_t insn,uint64_t entries,double ms,bool quiet=false){
        auto& h=band==3?moderate:band==2?severe:band==1?slow:normal;
        for(unsigned i=0;i<arm912::regions;++i){
            h.counts[i].add(sampler.counts[i]); sampler.counts[i]={};
        }
        for(unsigned i=0;i<arm915::count;++i){
            h.profile[i].add(sampler.profile[i],quiet);
            sampler.profile[i]={};
        }
        for(unsigned i=0;i<3;++i){
            h.loops[i].add(arm916::current[i]);arm916::current[i]={};
        }
        ++h.frames;
        if(quiet){++h.quietFrames;h.quietMs+=ms;h.quietInsn+=insn;h.quietOps+=sampler.seq.ops;}
        sampler.entry={};sampler.split={};
        sampler.outer={};sampler.normalNs=sampler.normalSamples=0;
        h.seq.add(sampler.seq);sampler.seq={};
        h.instructions+=insn;h.entries+=entries;h.ms+=ms;
        for(unsigned j=0;j<sampler.count;++j) h.add(sampler.data[j]);
        h.lost+=sampler.lost;
        sampler.lost=sampler.count=0;
    }
    void report(FILE* out,uint64_t frame){
        normal.report(out,frame,"le25");slow.report(out,frame,"25to32");moderate.report(out,frame,"32to50");severe.report(out,frame,"gt50");
    }
};
}
