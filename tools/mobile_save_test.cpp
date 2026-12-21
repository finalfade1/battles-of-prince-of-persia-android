// Use the real slot dispatcher and core serializer. The upstream test stubs
// supply device data without running a ROM or requiring an Android device.
#include "mobile_quicksave.h"
#include "scheduler.h"
#include "spu.h"
#include <cassert>
#include <filesystem>
#include <iostream>

void savestate_test_reset_io_state();
bool nds_io_cartridge_save_snapshot(const uint8_t** data,uint32_t* size,bool* dirty) {
    static uint8_t eeprom[8192]={42,15};
    *data=eeprom; *size=sizeof(eeprom); *dirty=true;
    return true;
}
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
        auto result = bpop_save_action(req,root.string(),id);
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
    namespace fs=std::filesystem;
    const fs::path dir=root.parent_path();
    auto backup=[&](unsigned req) {return bpop_save_action(req,root.string(),id);};
    auto reg=[&](){assert(scheduler_savestate_export(&loaded));return loaded.cpu[0].R[0];};
    assert(!backup(RestorePrevious).success && reg()==99);
    assert(backup(ExportSlot).success);
    fs::rename(dir/"outgoing.nss",dir/"incoming.nss");
    saved.cpu[0].R[0]=123;
    assert(scheduler_savestate_import(saved,nullptr));
    assert(backup(ExportPosition).success);
    assert(backup(ImportPosition).success && reg()==99);
    assert(backup(RestorePrevious).success && reg()==123);
    fs::rename(dir/"outgoing.nss",dir/"incoming.nss");
    saved.cpu[0].R[0]=456;
    assert(scheduler_savestate_import(saved,nullptr));
    assert(backup(ImportPosition).success && reg()==123);
    // Rejected files must not replace slot 1 or the pre-import recovery.
    assert(nds_savestate_save_core((dir/"incoming.nss").string(),
        {"other-build",id.rom_sha1},nullptr));
    assert(!backup(ImportPosition).success && reg()==123);
    assert(nds_savestate_save_core((dir/"incoming.nss").string(),
        {id.build_id,std::string(40,'a')},nullptr));
    assert(!backup(ImportPosition).success && reg()==123);
    fs::copy_file(root/"slot01.nss",dir/"incoming.nss",fs::copy_options::overwrite_existing);
    {
        std::fstream input(dir/"incoming.nss",std::ios::binary|std::ios::in|std::ios::out);
        input.seekg(8192); int b=input.get(); assert(b!=EOF);
        input.seekp(8192); input.put(static_cast<char>(b^1));
    }
    assert(!backup(ImportPosition).success && reg()==123);
    fs::resize_file(dir/"incoming.nss",10);
    assert(!backup(ImportPosition).success && reg()==123);
    assert(!fs::exists(dir/"before-import.tmp.nss"));
    assert(backup(RestorePrevious).success && reg()==456);
    assert(issue(2).success && reg()==99);
    assert(backup(ExportCartridge).success);
    assert(fs::file_size(dir/"outgoing.sav")==8192);
    std::ifstream cart(dir/"outgoing.sav",std::ios::binary);
    assert(cart.get()==42 && cart.get()==15);
    std::cout<<"Snapshot export, slot export, import, recovery, corrupt/foreign rejection and cartridge copy passed.\n";
    runtime_shutdown();
    std::cout << "Both CPUs restored. Slot 1 replacement verified." << std::endl;
}
