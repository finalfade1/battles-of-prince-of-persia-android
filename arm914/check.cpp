#include "outer918.h"
#include "entry919.h"
#include "arm_decode.h"
#include <random>
#include <cassert>
#include <cstring>
#include <string>
using namespace armv4t;
struct Memory: Bus {
    unsigned reads=0,last=0,writes=0,value=0,width=0;
    uint32_t read32(uint32_t a) override {++reads;last=a;return a*31337u;}
    uint8_t read8(uint32_t a) override {return read32(a);}
    uint16_t read16(uint32_t a) override {return read32(a);}
    void write8(uint32_t a,uint8_t v) override {++writes;last=a;value=v;width=8;}
    void write16(uint32_t a,uint16_t v) override {++writes;last=a;value=v;width=16;}
    void write32(uint32_t a,uint32_t v) override {++writes;last=a;value=v;width=32;}
    uint32_t access_cycles(uint32_t a,uint8_t w,bool seq) const override {return (a>>26)+w+seq;}
};
using namespace arm914;
int main(){
    std::mt19937 rng(914);
    unsigned pc,word,verified=0,outerWords=0,live19=0;
    while(scanf("%x%x",&pc,&word)==2){
        if(pc>arm919::load && pc<arm919::load+24){
            assert(arm919::words[(pc-arm919::load-4)/4]==word);++live19;
        }
        if(pc>arm918::load && pc<start){
            assert(arm918::words[(pc-arm918::load-4)/4]==word);++outerWords;
        }
        if(pc>start && pc<=start+32){
            assert(expected((pc-start-4)/4)==word);++verified;
        }
    }
    assert(!verified || verified==8);
    assert(!outerWords || outerWords==10);
    assert(!live19 || live19==5);
    std::mt19937 rng19(919);
    for(unsigned k=0;k<60000;++k){
        CPUState c{};
        for(auto& v:c.R)v=rng19();
        c.R[15]=arm919::load+4;
        c.cpsr.n=k&1;c.cpsr.z=k&2;c.cpsr.c=k&4;c.cpsr.v=k&8;
        CPUState ref;std::memcpy(&ref,&c,sizeof c);Memory mem;
        unsigned n=0,cap=k%6+1,bad=(k/6)%8;
        auto before=[&](unsigned at,unsigned word){
            assert(ref.R[15]==at && word==arm919::words[n]);
            return n==bad?Changed:Done;
        };
        auto after=[&](unsigned at,IrOp op,unsigned dst){
            auto i=ArmDecoder::decode(arm919::words[n],at);
            assert(i.op==op && i.rd==dst);
            uint32_t cycles=0;
            assert(Interpreter::step(ref,mem,i,&cycles)==Interpreter::Result::Normal);
            assert(!memcmp(&ref,&c,sizeof c) && cycles==1 && !mem.reads && !mem.writes);
            return ++n==cap;
        };
        auto r=arm919::entry(c,before,after);
        assert(n==r.n && !r.taken && !memcmp(&ref,&c,sizeof c));
        assert(r.stop==(n==5?Done:n==cap?Deadline:Changed));
    }
    printf("60000 entry comparisons passed, %u live words checked\n",live19);
    unsigned live918=0;
    for(unsigned k=0;k<100000;k++){
        CPUState x{};for(auto& v:x.R)v=rng();
        x.R[15]=arm918::load+4;
        if(k%3==0)x.R[2]=(x.R[14]>>10)&1023u;
        x.cpsr.c=k&1;x.cpsr.v=k&2;x.cpsr.z=k&4;
        CPUState y;std::memcpy(&y,&x,sizeof x);
        Memory mem;unsigned n=0,limit=k%11+1,reject=(k/11)%13;
        auto r=arm918::outer(x,[&](unsigned addr,unsigned raw){
            assert(addr==y.R[15] && raw==arm918::words[n]);
            return n==reject?Changed:Done;
        },[&](unsigned addr,IrOp op,arm912::Path path){
            auto i=ArmDecoder::decode(arm918::words[n],addr);
            assert(i.op==op);
            assert((path==arm912::Skipped)==(n>=2 && n<6));
            uint32_t cycles=0;
            assert(Interpreter::step(y,mem,i,&cycles)==Interpreter::Result::Normal);
            assert(cycles==1 && !mem.reads && !mem.writes);
            assert(!std::memcmp(&x,&y,sizeof x));
            ++live918;return ++n==limit;
        });
        assert(!r.taken && r.n==n && !std::memcmp(&x,&y,sizeof x));
        if(r.stop==Done)assert(n==10 || (n==2 && x.cpsr.z));
        else if(r.stop==Deadline)assert(n==limit);
        else assert(r.stop==Changed && n==reject);
    }
    printf("100000 outer sequence cases, %u steps, %u live words checked\n",live918,outerWords);
    unsigned matches=0,repeat=0,fall=0;
    for(unsigned k=0;k<120000;++k){
        CPUState x{};
        for(auto& v:x.R)v=rng();
        x.R[15]=start+4;x.R[1]=(k%3)?rng():(x.R[14]&1023);
        if(k%2)x.R[7]=k%5;
        x.cpsr.c=k&1;x.cpsr.v=k&2?true:false;
        CPUState y;std::memcpy(&y,&x,sizeof x);
        unsigned limit=k%10+1,reject=k%17,n=0;
        Memory mem;
        bool branched=false;
        auto result=measured(x,[&](unsigned addr,unsigned raw){
            assert(addr==y.R[15] && raw==expected(n));
            if(n==reject)return Changed;
            return Done;
        },[&](unsigned addr,IrOp op,arm912::Path path){
            auto i=ArmDecoder::decode(expected(n),addr);
            assert(i.op==op);
            uint32_t cycles=0;
            auto r=Interpreter::step(y,mem,i,&cycles);
            branched=r==Interpreter::Result::Branched;
            assert((path==arm912::Branch)==branched);
            assert(cycles==(branched?3u:1u));
            assert(std::memcmp(&x,&y,sizeof x)==0);
            return ++n==limit;
        });
        assert(n==result.n && result.taken==branched);
        assert(std::memcmp(&x,&y,sizeof x)==0);
        if(branched || n==8){
            assert(result.stop==Done);
            if(x.R[15]==start+40)++matches;
            else if(x.R[15]==start)++repeat;
            else {assert(x.R[15]==start+36);++fall;}
        }else assert(result.stop==(n==limit?Deadline:Changed));
    }
    assert(matches && repeat && fall);
    auto& s=arm910::sampler;
    assert(s.seq.attempts()==120000 && s.seq.timed==120000/1021);
    arm910::Totals totals;
    for(unsigned i=0;i<arm912::regions;++i)for(int j=0;j<30;++j)s.take(arm912::bases[i],false,true);
    for(int j=0;j<10;++j)s.take(0x02099010,false,true);
    totals.push(3,1000000,1000,25,true);
    assert(!s.seq.attempts());
    FILE* f=tmpfile();assert(f);totals.report(f,42);
    long pos=ftell(f);totals.report(f,43);assert(ftell(f)==pos);rewind(f);
    char buf[4096];std::string log;
    while(fgets(buf,sizeof buf,f))log+=buf;
    fclose(f);
    for(auto field:{"[seq914] end_frame=42 band=32to50 frames=1 attempts=120000","quiet_frames=1 quiet_t3_ms=25.000",
                    "[outside914] end_frame=42 band=32to50 outside_samples=10","region=02099000/A hits=10"})
        assert(log.find(field)!=std::string::npos);
    printf("120000 sequence tests passed, %u live guards checked, match=%u repeat=%u fall=%u\n",verified,matches,repeat,fall);
}
