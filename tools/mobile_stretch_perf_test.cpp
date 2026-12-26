#include "mobile_stretch.h"
#include "mobile_stretch_reference.h"
#include <array>
#include <cassert>
#include <chrono>
#include <iostream>
#include <random>
#include <vector>
int main() {
    std::mt19937 rng(6939);
    constexpr unsigned trials=20000;
    std::array<int16_t,4096> old_out{}, new_out{};
    BpopStretchReference baseline;
    BpopStretch optimized;
    for(unsigned trial=0;trial<trials;++trial) {
        const unsigned cap = trial%2 ? 65536:10003;
        static std::vector<int16_t> data(65536*2);
        if(trial%500==0)
            for(auto& v:data) v=static_cast<int16_t>(rng());
        const unsigned n = 512+rng()%1537, count=rng()%7000;
        const unsigned pos = trial%3==0 ? cap-1-rng()%n : rng()%cap;
        const bool classic=trial%11!=0;
        bpop_classic_audio.store(classic); bpop_classic_audio_reference.store(classic);
        old_out.fill(77);new_out.fill(77);
        auto a=baseline.process(data.data(),cap,pos,count,old_out.data(),n);
        auto b=optimized.process(data.data(),cap,pos,count,new_out.data(),n);
        assert(a==b && baseline.credit==optimized.credit && old_out==new_out);
    }
    bpop_classic_audio.store(true); bpop_classic_audio_reference.store(true);
    std::vector<int16_t> data(65536*2);
    for(auto& v:data) v=static_cast<int16_t>(rng());
    volatile uint64_t sum=0;
    auto bench=[&](auto& proc) {
        auto start=std::chrono::steady_clock::now();
        for(unsigned i=0;i<12000;++i) {
            unsigned pos=(i*503u)%65536;
            sum += proc.process(data.data(),65536,pos,3000,new_out.data(),1024);
        }
        return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    };
    auto old_ms=bench(baseline), new_ms=bench(optimized);
    std::cout<<"Overlap: "<<trials<<" original-vs-optimized stereo blocks exactly equal, including credit and consumed frames. Host synthetic time "
             <<old_ms<<" ms -> "<<new_ms<<" ms.\n";
    (void)sum;
}
