#include "NdsScanlineSchedule.h"
#include "mobile_audio.h"
#include "mobile_perf.h"
#include <array>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

using melonDS::NdsScanlineSchedule;
struct Span { int32_t top, bottom; };
static bool visible(Span p, int y) {
    return y >= p.top && (y < p.bottom || (y == p.top && p.bottom == p.top));
}

static void verify(const std::vector<Span>& ps, bool expect_indexed = false) {
    NdsScanlineSchedule s;
    for (unsigned i=0;i<ps.size();++i) assert(s.add(i, ps[i].top, ps[i].bottom));
    if (expect_indexed) assert(s.prefer_indexed(ps.size()));
    for (int y=0;y<192;++y) {
        std::vector<unsigned> expected, got;
        for (unsigned i=0;i<ps.size();++i) if (visible(ps[i],y)) expected.push_back(i);
        s.visit_line(y,ps.size(),[&](unsigned i){got.push_back(i);});
        assert(expected == got); // includes order, not only membership
    }
}
static uint64_t run_linear(const std::vector<Span>& ps) {
    uint64_t h=1;
    for (int y=0;y<192;++y)
        for (unsigned i=0;i<ps.size();++i)
            if(visible(ps[i],y)) h=(h*1099511628211ull) ^ (i+1);
    return h;
}
static uint64_t run_indexed(const std::vector<Span>& ps) {
    NdsScanlineSchedule s; 
    for (unsigned i=0;i<ps.size();++i) assert(s.add(i,ps[i].top,ps[i].bottom));
    if (!s.prefer_indexed(ps.size())) return run_linear(ps);
    uint64_t h=1;
    for (unsigned y=0;y<192;++y)
        s.visit_line(y,ps.size(),[&](unsigned i){h=(h*1099511628211ull) ^ (i+1);});
    return h;
}
int main() {
    verify({});
    verify({{-40,-1},{-4,6},{0,0},{191,191},{192,192},{70,30},{191,220},{INT32_MIN,INT32_MAX},{INT32_MAX,INT32_MAX}});
    std::mt19937 rng(27182);
    for (unsigned trial=0;trial<180;++trial) {
        const unsigned n=trial==0?2048:rng()%2049;
        std::vector<Span> v;
        for(unsigned i=0;i<n;++i) {
            int top=int(rng()%300)-50;
            int bottom=top+int(rng()%100)-10;
            v.push_back({top,bottom});
        }
        verify(v);
    }
    std::vector<Span> sparse, dense(2048,{0,192});
    for (unsigned i=0;i<2048;++i) {
        int top=int(rng()%192);
        sparse.push_back({top,top+1+int(rng()%12)});
    }
    verify(sparse,true); verify(dense);
    NdsScanlineSchedule dense_schedule, tiny;
    for(unsigned i=0;i<dense.size();++i) assert(dense_schedule.add(i,0,192));
    assert(!dense_schedule.prefer_indexed(2048));
    assert(tiny.add(0,3,8)); assert(!tiny.prefer_indexed(1));
    volatile uint64_t digest=0;
    assert(run_linear(sparse)==run_indexed(sparse));
    auto bench=[&](auto fn){
        auto start=std::chrono::steady_clock::now();
        for(int i=0;i<300;++i) digest ^= fn(sparse)+i;
        return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    };
    auto linear=bench(run_linear), indexed=bench(run_indexed);
    std::cout<<"Geometry visitation: 184 edge/random scenes, ordered parity. Sparse synthetic index "
             <<linear<<" ms linear, "<<indexed<<" ms indexed (300 iterations; host only).\n";

    constexpr unsigned rate=32728;
    BpopMobileAudioPolicy old(rate), policy(rate);
    for(unsigned i=1;i<=2;++i) { old.observe_underruns(i); policy.observe_underruns(i); }
    unsigned old_skips=0, new_skips=0;
    // 3 queued blocks: moderate reserve at the elevated target (4 blocks).
    for(unsigned i=0;i<60;++i) {
        old_skips += old.skip_present(3072,true);
        new_skips += policy.skip_present(3072,true,true);
    }
    assert(old_skips==40 && new_skips<old_skips);
    // A fresh critical depletion immediately restores the established limit.
    unsigned critical=0;
    for(unsigned i=0;i<30;++i) critical += policy.skip_present(1024,true,true);
    assert(critical==20);
    for(unsigned i=0;i<10;++i) assert(!policy.skip_present(12288,true,true));
    unsigned heavy=0;
    for(unsigned i=0;i<30;++i) heavy+=policy.skip_present(3072,true,false);
    assert(heavy==20);
    assert(!policy.skip_present(0,false,true));
    std::cout<<"Recovery policy: moderate/fast skips "<<old_skips<<" -> "<<new_skips
             <<"/60; critical/heavy unchanged.\n";
    NdsMobileFrameWindow w;
    w.observe(14000,1000000,false,120);
    w.observe(25001,1000000,true,430);
    assert(w.frames==2 && w.skipped==1 && w.slow==1 && w.severe==1);
    assert(w.polygon_peak==430 && w.polygon_sum==550 && w.peak_ms(1000000)==25.001);
    assert(nds_mobile_bucket_ms(2000000,0,1,2,true,100,10)==1);
    assert(nds_mobile_bucket_ms(2000000,0,1,2,false,100,10)==10);
    assert(nds_mobile_bucket_ms(1,10,1,2,true,100,10)==0);
    assert(nds_mobile_bucket_ms(2000000,0,1,2,false,100,0)==0);
    std::cout<<"Frame telemetry: peak, budget, skipped, polygons, exact/sampled deltas and reset guards passed.\n";
    (void)digest;
}
