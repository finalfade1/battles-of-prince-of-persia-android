#include "hot910.h"
#include <cassert>
#include <string>
int main(){
    using namespace arm915;
    arm910::Totals totals;
    auto& s=arm910::sampler;
    for(unsigned i=first;i<arm912::regions;++i){
        auto& p=s.profile[i-first];
        unsigned base=arm912::bases[i];
        assert(arm912::region(base)==i && arm912::region(base+255)==i);
        Window w;
        w.start(i,base+12);
        for(int n=0;n<8;++n){assert(w.active);p.observe(w,false,false,false);}
        assert(!w.active && p.starts[3]==1);
        w.start(i,base+252);p.observe(w,false,false,false);
        w.start(i,base);p.observe(w,false,true,false);
        w.start(i,base);p.observe(w,true,false,false);
        w.start(i,base);p.observe(w,false,false,true);
        w.start(i,base);p.observe(w,false,false,false);p.finish(w,Exit);
        for(auto n:p.ends)assert(n==1);
        assert(!w.active && p.ops==6 && p.slowOps==1);
        s.counts[i].path[arm912::Alu]=12;
        s.take(base,false,true,1,arm912::Alu);
    }
    s.take(0x02057114,false,true);
    totals.push(3,150,4,12,true);
    for(auto& p:s.profile)assert(!p.ops);
    FILE* f=tmpfile();assert(f);
    totals.report(f,80);long bytes=ftell(f);totals.report(f,81);assert(ftell(f)==bytes);
    rewind(f);char buf[4096];unsigned rows=0,other=0;
    while(fgets(buf,sizeof buf,f)){
        std::string l=buf;
        if(l.find("[arm915]")==0){
            ++rows;
            for(auto k:{"timed_ops=6 ","quiet_samples=6 ","full8=1 branch=1 fallback=1 poll=1 boundary=1 exit=1","candidate_pc="})
                assert(l.find(k)!=std::string::npos);
        }
        if(l.find("[outside914]")==0){
            ++other;assert(l.find("outside_samples=1 ")!=std::string::npos);
            assert(l.find("region=02057100/A")!=std::string::npos);
        }
    }
    fclose(f);assert(rows==4 && other==1);
    puts("915 region timing, eight-step windows, all end reasons, quiet split and reset passed");
}
