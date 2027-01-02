#include "probe029.h"
#include <cassert>
#include <string>
int main(){
    probe029::Buffer buf;
    probe029::Snapshot a{},b{};
    a.cpu_valid=b.cpu_valid=true;
    b.cpu_ns=7000000; b.wait=2000000; b.raster=4000000;
    b.fence3d.elapsed_ns=1000000;
    b.worker={5000000,3000000,1};
    b.emu.rounds=31; b.emu.sampled_rounds=1;
    FILE* f=tmpfile();assert(f);
    b.stats.instructions[0]=3000;b.stats.entries[0]=2;
    b.emu.ticks[NDS_EMU_TIER3_ARM9]=90000;
    for(unsigned i=0;i<70;i++){
        arm916::current[0].ops=3;arm916::current[0].ends[arm916::Finished]=1;
        arm916::current[1].ops=4;arm916::current[1].ends[arm916::Limit]=1;
        arm916::current[2].reads=2;arm916::current[2].busy=1;arm916::current[2].repeat=1;
        auto& sm=arm910::sampler;
        sm.entry.ops=3;sm.entry.stops[arm914::Deadline]=1;
        sm.entry.timedOps=3;sm.entry.ns=88;
        sm.split.add(1,0x0205736c,60);sm.split.add(1,0x02057374,40);
        sm.split.add(0,0x02057050,30);sm.split.add(2,0x01ffdc20,50);sm.split.add(3,0x01ffddf4,65);
        sm.outer.ops=10;sm.outer.stops[arm914::Done]=1;
        sm.outer.timedOps=10;sm.outer.ns=201;
        sm.seq.ops=4;sm.seq.stops[arm914::Deadline]=1;
        sm.counts[1].path[arm912::Alu]=19;
        sm.normalSamples=2;sm.normalNs=100;
        arm910::sampler.counts[4].path[arm912::Store]=i;
        arm910::sampler.counts[5].path[arm912::Address]=1;
        arm910::sampler.take(0x02000014u,i==0,true);
        buf.record(f,a,b,i,25000+i,1000000,300,200,11,2,547,true,i*10000ull,i%2);
    }
    assert(buf.used==5);
    buf.flush_pending(f,69);assert(!buf.used);
    buf.report(f,69,1000000);
    rewind(f);
    char line[4096];unsigned n=0,h=0,spans=0,phases=0;
    while(fgets(line,sizeof line,f)){
        std::string s=line;
        if(s.find("[phase918]")==0){
            assert(s.find("f="+std::to_string(phases++)+" ")!=std::string::npos);
            assert(s.find("region573=19 think_ops=3 inner_ops=4 outer_ops=10 normal_ops=2 ")!=std::string::npos);
            assert(s.find("entry_ops=3 entry_tries=1 entry_done=0 entry_limit=1 entry_changed=0 entry_other=0 entry_sample_ops=3 entry_ns=88")!=std::string::npos);
            assert(s.find("stack573_n=1 stack573_ns=60 load573_n=1 load573_ns=40 adj570_n=1 adj570_ns=30 adjdc_n=1 adjdc_ns=50 adjdd_n=1 adjdd_ns=65")!=std::string::npos);
            assert(s.find("outer_sample_ops=10 outer_ns=201 normal_samples=2 normal_ns=100 inner_limit=1 ")!=std::string::npos);
        }
        if(s.find("[span917]")==0){
            ++spans;
            assert(s.find("first=0 last=69 frames=70 over25=69")!=std::string::npos);
            if(s.find("path=battle")!=std::string::npos){
                assert(s.find("setup_ops=280 transfer_ops=0 think_ops=0 reads=140 busy=70 limit=70")!=std::string::npos);
            }else assert(s.find("think_ops=210")!=std::string::npos);
        }
        if(s.find("[arm910]")==0){
            ++h;
            if(s.find("band=le25 ")!=std::string::npos){
                assert(s.find("insn=3000 entries=2 samples=1 direct=1")!=std::string::npos);
                assert(s.find("region=02000000/T hits=1")!=std::string::npos);
            }else{
                assert(s.find("band=25to32 ")!=std::string::npos);
                assert(s.find("region=02000000/A hits=69")!=std::string::npos);
            }
        }
        if(s.find("[slow029]")==0){
            ++n;
            assert(s.find("elapsed_ms="+std::to_string(n*10)+".000 streak_frames="+std::to_string(n)+" ")!=std::string::npos);
            assert(s.find("think_ops=3 battle_ops=4 status_reads=2 busy=1 retries=1")!=std::string::npos);
            assert(s.find("t3_insn=3000 t3_entries=2")!=std::string::npos);
            assert(s.find("f="+std::to_string(n)+" ")!=std::string::npos);
            assert(s.find("quiet="+std::to_string(n%2)+" fast913="+std::to_string(n+19)+" fallback913=1")!=std::string::npos);
            assert(s.find("cpu=7.000 ")!=std::string::npos);
            assert(s.find("wait2=2.000 wait3=1.000 work3=5.000 cpu3=3.000 jobs3=1")!=std::string::npos);
            assert(s.find("q=547 recover=1 skips_total=11 empty_total=2")!=std::string::npos);
        }
    }
    assert(n==69 && h==2 && spans==2 && phases==70);
    assert(!arm910::sampler.entry.ops && !arm910::sampler.split.samples[0]);
    assert(!arm910::sampler.outer.ops && !arm910::sampler.normalNs);
    for(unsigned i=70;i<80;++i)buf.record(f,a,b,i,16000,1000000,0,0,0,0,0,false,690000ull+(i-69)*16000ull);
    assert(buf.nphase==8 && !buf.phases[7].active);
    arm910::sampler.outer.stops[arm914::Changed]=1;
    buf.record(f,a,b,80,16000,1000000,0,0,0,0,0,false,866000);
    assert(buf.nphase==9 && buf.phases[8].outer.stops[arm914::Changed]==1);
    buf.record(f,a,b,81,16000,1000000,0,0,0,0,0,false,3000000);
    assert(!buf.nphase && !buf.context);
    for(int i=0;i<1025;i++)arm910::sampler.take(0x02000004,false,false);
    buf.record(f,a,b,70,50001,1000000,300,200,11,2,547,true,0);
    assert(buf.hot.severe.samples==1024 && buf.hot.severe.lost==1 && !buf.hot.severe.mapped);
    fclose(f);
    puts("029 cutoff, wait, worker, queue, buffer rollover and pause flush passed");
}
