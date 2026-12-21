#include "mobile_audio.h"
#include "mobile_stretch.h"
#include <array>
#include <cassert>
#include <cmath>
#include <iostream>

int main() {
    constexpr unsigned rate=32728, capacity=65536, frames=1024;
    BpopMobileAudioPolicy policy(rate);
    policy.set_quantum(frames);
    for (unsigned i=1; i<=22; ++i) {
        assert(policy.observe_underruns(i));
        assert(!policy.observe_underruns(i));
        assert(policy.steady_frames() <= 12288);
        assert(policy.refill_frames() == 6144);
        assert(policy.restart_frames() == 8192);
    }
    std::array<int16_t,capacity*2> samples{};
    std::array<int16_t,frames*2> block{};
    for(unsigned i=0; i<capacity; ++i) {
        // Stereo polarity makes cross-channel mixing detectable. An exact
        // period of 128 also lets us check that a best-match splice is exact.
        samples[2*i]=static_cast<int16_t>(28000*std::sin(i%128*6.283185307179586/128));
        samples[2*i+1]=-samples[2*i];
    }
    BpopStretch stretch{};
    const unsigned wrap = capacity - 300;
    // Zero tells SDL to copy original stereo pairs without any splice.
    assert(bpop_classic_audio.load());
    bpop_classic_audio.store(false);
    block.fill(123);
    for(unsigned q=0; q<=12288; ++q) {
        assert(stretch.process(samples.data(),capacity,wrap,q,block.data(),frames)==0);
        assert(stretch.credit==0);
    }
    for(auto v : block) assert(v==123);
    bpop_classic_audio.store(true);
    stretch = {};
    assert(bpop_classic_audio.load());
    for(unsigned q : {547u,548u,767u,6656u,8192u})
        assert(stretch.process(samples.data(),capacity,wrap,q,block.data(),frames)==0);
    assert(stretch.process(samples.data(),capacity,wrap,8192,block.data(),frames)==0);
    assert(stretch.process(samples.data(),capacity,wrap,256,block.data(),frames)==0);
    const auto used = stretch.process(samples.data(),capacity,wrap,4096,block.data(),frames);
    assert(used==896);
    for(unsigned i=0; i<frames; ++i){
        assert(block[i*2] == samples[2*((wrap+i)%capacity)]);
        assert(block[i*2+1] == -block[i*2]);
    }
    // Synthetic ten seconds with a slow producer. Use the device's actual
    // callback size and frequency. No game or phone runtime is simulated.
    unsigned read=wrap, queued=8192, starved=0, raw_queue=queued, raw_starved=0;
    for(unsigned t=0; t<320; ++t) {
        unsigned n=stretch.process(samples.data(),capacity,read,queued,block.data(),frames);
        if (n) {
            assert(n >= frames*3/4 && n < frames && n<=queued);
            for (unsigned i=0; i<frames; ++i) assert(block[i*2] == -block[i*2+1]);
        } else {
            if(queued<frames) ++starved;
            n=std::min(queued,frames);
        }
        read=(read+n)%capacity;
        queued-=n;
        if(raw_queue < frames) ++raw_starved;
        raw_queue-=std::min(raw_queue,frames);
        // Approximately 54 frames per second compared with 59.8 nominal.
        const unsigned added = (t%3==0) ? 547 : 1094;
        queued+=added;
        raw_queue+=added;
        assert(queued < capacity);
    }
    assert(starved == 0 && raw_starved > 0);
    bpop_classic_audio.store(false);
    stretch.credit=100;
    assert(stretch.process(samples.data(),capacity,wrap,4096,block.data(),frames)==0);
    assert(stretch.credit==0);
    std::cout << "Natural bypass and Classic mode switching passed.\n";
    std::cout << "Stereo splice, ring wrap and refill bounds passed. Synthetic short pulls "
              << raw_starved << " unadjusted, " << starved << " adjusted." << std::endl;
}
