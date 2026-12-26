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
    // Use the established relief policy under real load or critical audio
    // starvation. Only relax it after six consecutive frames with measured
    // emulation headroom and >= two complete output pulls buffered.
    // The default argument retains the original policy for other callers.
    bool skip_present(uint32_t queued, bool active, bool headroom = false) {
        if (!active || !headroom) fast_streak_ = 0;
        else if (fast_streak_ < 6) ++fast_streak_;
        const bool low = active && queued < std::max(quantum_ * 3, steady_frames() / 3);
        if (!low) {
            recovery_slot_ = 0;
            consecutive_skips_ = 0;
            return false;
        }
        if (fast_streak_ >= 6 && queued >= quantum_ * 2) {
            // In the moderate reserve band, render three of every four
            // frames instead of only one of three. Critical reserve always
            // overrides this immediately, even if emulation remains fast.
            ++recovery_slot_;
            if (recovery_slot_ < 4) {
                consecutive_skips_ = 0;
                return false;
            }
            recovery_slot_ = 0;
        } else {
            recovery_slot_ = 0;
        }
        if (consecutive_skips_ < 2) {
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
    uint32_t fast_streak_ = 0, recovery_slot_ = 0;
    uint64_t last_underruns_ = 0, skipped_ = 0;
};
