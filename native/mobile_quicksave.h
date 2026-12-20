#pragma once
#include "savestate_slots.h"

// The runtime numbers slots like the desktop F-keys, starting at 1.
inline NdsSavestateSlotCommand bpop_quick_command(unsigned request) {
    constexpr unsigned slot = 1;
    static_assert(slot >= 1 && slot <= NDS_SAVESTATE_SLOT_COUNT);
    return {(request & 1u) ? NdsSavestateSlotAction::Save : NdsSavestateSlotAction::Load, slot};
}
