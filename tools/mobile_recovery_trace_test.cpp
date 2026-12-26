#include "mobile_recovery_trace.h"
#include <cassert>
#include <cstring>
int main() {
    NdsRecoveryTrace trace;
    for(unsigned i=1;i<=120;++i){
        NdsRecoverySample row{};
        row.core=i*1000;row.interval=20000;row.work=row.core+3000;
        row.pre_present=1000;row.present=1000;row.drain=1000;
        row.audio_valid=true;row.playing=true;row.queue_before=1024;row.queue_after=2048;
        if(i==1){row.skipped=true;row.refill=true;row.underruns=1;row.playing=false;row.recovering=true;}
        assert(trace.add(row));
        assert(NdsRecoveryTrace::residual(row)==0);
    }
    assert(trace.full()&&!trace.add({}));
    auto stats=trace.stats(&NdsRecoverySample::core);
    assert(stats.sum==7260000 && stats.p95==114000 && stats.peak==120000);
    auto* f=std::tmpfile();assert(f);
    trace.write(f,1000000,32768,120,2400000);
    std::rewind(f);char line[2048]{};assert(std::fgets(line,sizeof line,f));std::fclose(f);
    assert(std::strstr(line,"frames=120")&&std::strstr(line,"core_p95=114.00"));
    assert(std::strstr(line,"skipped=1 fast_skips=1")&&std::strstr(line,"queue_min_ms=31.25"));
    assert(std::strstr(line,"underruns=1 refill=1 restarted=0 recovery_frames=1 paused_frames=1"));
    trace.clear();assert(!trace.full()&&trace.count==0&&trace.stats(&NdsRecoverySample::core).p95==0);
    NdsRecoverySample bad{};bad.work=1;bad.core=3;assert(NdsRecoveryTrace::residual(bad)==0);
    std::puts("PASS: fixed-capacity recovery trace statistics, overflow guard, reset, log counters");
}
