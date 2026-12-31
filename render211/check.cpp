#include "Render211.h"
#include "NdsScanlineFence.h"
#include <cassert>
#include <string>
#include <thread>
struct Snapshot {
    struct {uint64_t elapsed_ns,done_ns;} fence3d;
    struct {uint64_t wall,cpu,jobs;} worker;
};
int main(){
    render211::Report report;
    Snapshot a{},b{{7000000,2000000},{20000000,18000000,1}};
    FILE* out=tmpfile();assert(out);
    for(unsigned i=1;i<=7;++i){
        auto& d=render211::current;
        d={};
        if(i==4){d.newList=true;d.submit(false,true,false,128);}
        else if(i==5){d.settings=true;d.submit(false,false,true,32);}
        else d.submit(true,false,false,0);
        if(i==6)report.input();
        report.record(out,i,i*1000,1000,30,a,b,false,i==4,i>=5);
    }
    report.flush(out,7);report.reset();
    rewind(out);
    std::string lines;
    char tmp[2048];while(fgets(tmp,sizeof tmp,out))lines+=tmp;
    fclose(out);
    assert(lines.find("end_frame=3 quiet=1 frames=1")!=std::string::npos);
    assert(lines.find("end_frame=4 quiet=1 frames=1 over25=1 skip=1 empty=0 wait5=1")!=std::string::npos);
    assert(lines.find("scan_wait_ms=7.000 done_wait_ms=2.000")!=std::string::npos);
    assert(lines.find("reuse=0 new_list=1 settings=0 texture=1 palette=0 other=0 drawn_polys=128")!=std::string::npos);
    assert(lines.find("reuse=0 new_list=0 settings=1 texture=0 palette=1 other=0 drawn_polys=32")!=std::string::npos);
    assert(lines.find("end_frame=6 quiet=0 frames=1")!=std::string::npos);
    assert(lines.find("end_frame=7 quiet=0 frames=1")!=std::string::npos);
    melonDS::NdsScanlineWaitEnable(true);
    melonDS::NdsScanlineFence fence;
    fence.Reset();fence.Publish(1);fence.Wait(1);
    assert(!melonDS::NdsScanlineWaitSnapshot().paths);
    std::thread worker([&]{std::this_thread::sleep_for(std::chrono::milliseconds(10));fence.Publish(192);});
    fence.Wait(192);worker.join();
    auto wait=melonDS::NdsScanlineWaitSnapshot();
    assert(wait.paths==1&&wait.elapsed_ns>0);
    puts("PASS: quiet transition, reuse, redraw reasons, input, skip, CPU, blocked row and flush");
}
