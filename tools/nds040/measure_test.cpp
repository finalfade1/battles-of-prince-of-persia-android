#include "nds040_measure.h"
#include <cassert>
int main(int argc,char** argv){
    assert(argc==2);
    FILE* out=std::fopen(argv[1],"w");assert(out);
    Nds040Measure m;
    const bool opt=std::strcmp(NDS040_VARIANT,"candidate")==0;
    m.begin(out,100000,1000000,32728,3,7,"test");
    for(unsigned f=1;f<=840;f++){
        const uint64_t core=(opt?9500:12000)+(f%10)*100;
        m.observe(out,100000ull+16667ull*f,f,core,500,16667-core-500,false,true,false,false,true,3000,8192,1024,3,7,0,0);
    }
    m.end(out,840,4,9);std::fclose(out);
}
