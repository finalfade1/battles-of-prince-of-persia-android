#pragma once
#include "savestate_slots.h"

// The runtime numbers slots like the desktop F-keys, starting at 1.
inline NdsSavestateSlotCommand bpop_quick_command(unsigned request) {
    constexpr unsigned slot = 1;
    static_assert(slot >= 1 && slot <= NDS_SAVESTATE_SLOT_COUNT);
    return {(request & 1u) ? NdsSavestateSlotAction::Save : NdsSavestateSlotAction::Load, slot};
}

#include "io.h"
#include <filesystem>
#include <fstream>

// Executed by the scheduler thread between frames, never from a file picker.
// States for this title are kept in states/<ROM SHA-1>/slot01.nss. The
// Android document bridge uses only fixed private filenames in states/.
enum BpopBackupRequest : unsigned {
    ImportPosition=4, RestorePrevious=8, ExportSlot=16,
    ExportPosition=32, ExportCartridge=64
};

inline NdsSavestateSlotResult bpop_save_action(unsigned request,
        const std::string& directory, const NdsSavestateIdentity& identity) {
    if (request == 1 || request == 2)
        return nds_savestate_slot_execute(directory,identity,bpop_quick_command(request));

    namespace fs = std::filesystem;
    NdsSavestateSlotResult result{};
    const auto root = fs::path(directory).parent_path();
    result.command = {NdsSavestateSlotAction::Save,1};
    auto fail = [&](std::string error) {
        result.message = std::move(error);
        return result;
    };
    if (root.empty() || fs::path(directory).filename() != identity.rom_sha1)
        return fail("No backup directory for this game.");
    const auto incoming = root / "incoming.nss";
    const auto recovery = root / "before-import.nss";
    const auto pending = root / "before-import.tmp.nss";
    const auto outgoing = root / "outgoing.nss";
    std::error_code ec;
    std::string error;
    if (!nds_savestate_check_eligibility(&error)) return fail(error);
    switch(request) {
    case ExportSlot: {
        const auto path = nds_savestate_slot_path(directory,1,&error);
        if (path.empty() || !fs::is_regular_file(path,ec))
            return fail("Slot 1 is empty. Choose Back up current position.");
        if (!fs::copy_file(path,outgoing,fs::copy_options::overwrite_existing,ec))
            return fail("Could not prepare slot 1 for export.");
        result.message = "Quick save ready";
        break;
    }
    case ExportPosition:
        if (!nds_savestate_save_core(outgoing.string(),identity,&error)) return fail(error);
        result.message = "Current position ready";
        break;
    case ExportCartridge: {
        // The canonical .sav intentionally stays detached after a state load.
        // Snapshot the current EEPROM instead of copying the older file.
        const uint8_t* data = nullptr;
        uint32_t bytes = 0;
        bool dirty = false;
        if (!nds_io_cartridge_save_snapshot(&data,&bytes,&dirty) || !data || bytes != 8192)
            return fail("No cartridge data is available.");
        std::ofstream file(root / "outgoing.sav",std::ios::binary|std::ios::trunc);
        file.write(reinterpret_cast<const char*>(data),bytes);
        file.close();
        if (!file) return fail("Could not prepare cartridge data.");
        result.message = "Cartridge data ready";
        break;
    }
    case ImportPosition:
    case RestorePrevious: {
        const bool importing = request == ImportPosition;
        const auto path = importing ? incoming : recovery;
        if (!fs::is_regular_file(path,ec))
            return fail(importing ? "No backup selected." : "No pre-import position yet.");
        if (fs::file_size(path,ec) > 32u*1024u*1024u || ec)
            return fail("Invalid quick save size.");
        // Keep both the prior recovery point and slot 1 untouched on rejection.
        if (importing && !nds_savestate_save_core(pending.string(),identity,&error))
            return fail("Could not protect current position. " + error);
        if (!nds_savestate_load_core(path.string(),identity,&error)) {
            if (importing) fs::remove(pending,ec);
            return fail("Could not load backup. " + error);
        }
        if (importing) {
            fs::rename(pending,recovery,ec);
            if (ec) {
                if (nds_savestate_load_core(pending.string(),identity,&error)) {
                    nds_savestate_reset_host_history();
                    return fail("Import cancelled. Could not store recovery position.");
                }
                // State did change. Force the frontend to invalidate its caches.
                result.message = "Loaded, but recovery failed. Slot 1 is unchanged.";
            } else {
                result.message = "Imported. Use Quick save to update slot 1.";
            }
        } else {
            result.message = "Restored pre-import position. Slot 1 unchanged.";
        }
        nds_savestate_reset_host_history();
        result.command.action = NdsSavestateSlotAction::Load;
        break;
    }
    default: return fail("Unrecognized save request.");
    }
    result.success=true;
    return result;
}
