#pragma once
#include <algorithm>
#include <cstdint>

// Android output pulls in blocks. Keep several complete blocks plus a
// scheduling reserve instead of pacing down to less than one device pull.
class BpopMobileAudioPolicy {
public:
    explicit BpopMobileAudioPolicy(uint32_t rate, uint32_t capacity = 65536)
        : rate_(rate), capacity_(capacity) {}

    void set_quantum(uint32_t frames) { quantum_ = std::max(quantum_, frames); }
    uint32_t steady_frames() const {
        const uint32_t baseline = std::max(round_up(rate_ / 4), quantum_ * 4);
        return std::min(capacity_ / 2, baseline + extra_);
    }
    uint32_t restart_frames() const {
        // A resume or state load should not inherit a long prebuffer.
        return std::min(capacity_ - 8192, std::max(round_up(rate_ / 4), 4 * quantum_));
    }
    uint32_t refill_frames() const {
        return std::min(restart_frames(), std::max(3 * quantum_, round_up(rate_ / 6)));
    }
    // A burst of callbacks counts as one recovery. Raise the reserve by two
    // output blocks, up to four additional blocks, and refill before restarting playback.
    bool observe_underruns(uint64_t total) {
        const bool changed = total > last_underruns_;
        last_underruns_ = total;
        if (changed) extra_ = std::min(quantum_ * 4, extra_ + quantum_ * 2);
        return changed;
    }
    bool skip_present(uint32_t queued, bool active) {
        const bool low = active && queued < std::max(quantum_ * 3, steady_frames() / 3);
        // Keep a drawing opportunity every other frame with three full pulls left.
        const unsigned limit = queued >= 3 * quantum_ ? 1u : 2u;
        if (low && consecutive_skips_ < limit) {
            ++consecutive_skips_;
            ++skipped_;
            return true;
        }
        consecutive_skips_ = 0;
        return false;
    }
    uint64_t skipped() const { return skipped_; }
private:
    static uint32_t round_up(uint32_t n) { return (n + 1023u) / 1024u * 1024u; }
    uint32_t rate_, capacity_, quantum_ = 1024, extra_ = 0;
    uint32_t consecutive_skips_ = 0;
    uint64_t last_underruns_ = 0, skipped_ = 0;
};
