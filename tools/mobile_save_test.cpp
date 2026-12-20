// Use the real slot dispatcher and core serializer. The upstream test stubs
// supply device data without running a ROM or requiring an Android device.
#include "mobile_quicksave.h"
#include "scheduler.h"
#include "spu.h"
#include <cassert>
#include <filesystem>
#include <iostream>

void savestate_test_reset_io_state();
void nds_io_debug_history_reset() {}
void net_ring_reset() {}
void nds_gpu2d_profile_reset() {}
void nds_gpu3d_debug_history_reset() {}
void coverage_pages_reset() {}
void nds_diagnostics_reset_performance_history() {}

int main(int argc, char **argv) {
    assert(argc == 2);
    const NdsSavestateIdentity id{"3a57236-dirty","0479d4a27a41987942ee90dc954d85832f4eac93"};
    const auto root = std::filesystem::path(argv[1]) / id.rom_sha1;
    auto issue = [&](unsigned req) {
        auto cmd = bpop_quick_command(req);
        assert(cmd.slot == 1);
        auto result = nds_savestate_slot_execute(root.string(), id, cmd);
        std::cout << result.message << std::endl;
        return result;
    };
    runtime_init(nullptr);
    bus_init();
    cp15_reset();
    scheduler_init();
    nds_spu_reset();
    savestate_test_reset_io_state();
    scheduler_reset_cpu(0,0xffff0100u,0xd3u);
    scheduler_reset_cpu(1,0x100u,0xd3u);
    assert(!issue(2).success);
    NdsSchedulerSaveState saved{};
    assert(scheduler_savestate_export(&saved));
    saved.cpu[0].R[0] = 0x12345678;
    saved.cpu[1].R[0] = 0x77774242;
    assert(scheduler_savestate_import(saved, nullptr));
    assert(issue(1).success);
    assert(std::filesystem::file_size(root / "slot01.nss") > 4*1024*1024);
    assert(!std::filesystem::exists(root / "slot00.nss"));
    scheduler_reset_cpu(0,0xffff0000u,0xd3u);
    scheduler_reset_cpu(1,0u,0xd3u);
    assert(issue(2).success);
    NdsSchedulerSaveState loaded{};
    assert(scheduler_savestate_export(&loaded));
    assert(loaded.cpu[0].R[0] == 0x12345678 && loaded.cpu[1].R[0] == 0x77774242);
    saved.cpu[0].R[0] = 99;
    assert(scheduler_savestate_import(saved, nullptr));
    assert(issue(1).success);
    scheduler_reset_cpu(0,0xffff0000u,0xd3u);
    assert(issue(2).success && scheduler_savestate_export(&loaded));
    assert(loaded.cpu[0].R[0] == 99);
    runtime_shutdown();
    std::cout << "Both CPUs restored. Slot 1 replacement verified." << std::endl;
}
