#pragma once
#include <array>
#include <atomic>
#include <condition_variable>
#include <cassert>
#include "NdsScanlineWaitTelemetry.h"
#include <mutex>
#include <cstdint>

// Host-only line readiness; not guest state. The renderer has one producer.
// Waiters can request arbitrary/repeated lines. Reset only at a quiescent
// frame boundary (all previous consumers and the producer finished).
namespace melonDS {
class NdsScanlineFence {
public:
    static constexpr int Height=192;
    static constexpr int NoRequest=Height+1;

    void Reset() {
        std::lock_guard<std::mutex> lock(mutex_);
        for (auto n: pending_) { assert(n==0); (void)n; }
        next_.store(NoRequest,std::memory_order_seq_cst);
        ready_.store(0,std::memory_order_seq_cst);
    }

    // Exactly the number of complete/finalized rows, never the row being drawn.
    // No mutex or semaphore post when no blocked consumer needs this line.
    void Publish(int completed) {
        assert(completed>=0 && completed<=Height);
        ready_.store(completed,std::memory_order_seq_cst);
        if (completed<next_.load(std::memory_order_seq_cst)) return;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if(completed<next_.load(std::memory_order_relaxed)) return;
            // Retire satisfied requests here so later rows don't wake again
            // while a satisfied consumer is waiting for CPU time.
            RecomputeNext(completed);
#ifdef NDS_SCANLINE_FENCE_LAB
            ++wake_count_;
#endif
        }
        cv_.notify_all();
    }

    // target is a count, so target==line+1 for a zero-based scanline.
    void Wait(int target) {
        if(target<=0 || target>Height) return;
        if(ready_.load(std::memory_order_acquire)>=target) return;
        NdsScanlineWaitScope timing211;
        std::unique_lock<std::mutex> lock(mutex_);
        if(ready_.load(std::memory_order_seq_cst)>=target) return;
        ++pending_[target]; ++total_;
        if(target>highest_) highest_=target;
        if(target<next_.load(std::memory_order_relaxed))
            next_.store(target,std::memory_order_seq_cst);
        // Register the request before rechecking progress. Sequentially
        // consistent ready/next operations exclude a missed wake between
        // the registration and the producer's publish/check pair.
        cv_.wait(lock,[&]{return ready_.load(std::memory_order_seq_cst)>=target;});
        --pending_[target]; --total_;
        if(!total_) {
            highest_=0;
            next_.store(NoRequest,std::memory_order_seq_cst);
        } else {
            while(highest_>0 && !pending_[highest_]) --highest_;
            // Only the producer may retire *other* satisfied requests.
            // Another consumer could otherwise hide a sleeping waiter from
            // a publisher that stored ready but has not acquired this lock.
            if(next_.load(std::memory_order_relaxed)==target && !pending_[target])
                RecomputeNext(0);
        }
    }

#ifdef NDS_SCANLINE_FENCE_LAB
    uint64_t LabWakeCount() { std::lock_guard<std::mutex> lock(mutex_); return wake_count_; }
#endif

private:
    void RecomputeNext(int completed) {
        int target=completed+1;
        while(target<=highest_ && !pending_[target]) ++target;
        if(target>highest_) target=NoRequest;
        next_.store(target,std::memory_order_seq_cst);
    }
    std::atomic<int> ready_{Height};
    std::atomic<int> next_{NoRequest};
    std::mutex mutex_;
    std::condition_variable cv_;
    std::array<unsigned,Height+1> pending_{};
    int highest_=0;
    unsigned total_=0;
#ifdef NDS_SCANLINE_FENCE_LAB
    uint64_t wake_count_=0;
#endif
};
} // namespace melonDS
