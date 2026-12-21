#include <pthread.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>
#include <sys/stat.h>

int nds_game_main(int argc,char** argv);
struct Run {int argc;char** argv;int result=1;};
static void* run(void* context){auto* r=static_cast<Run*>(context);r->result=nds_game_main(r->argc,r->argv);return nullptr;}
extern "C" int SDL_main(int argc,char** argv){
    setenv("NDS_MOBILE","1",1);setenv("NDS_HOSTPROF","off",1);
    setenv("SDL_AUDIODRIVER","android",1);
    // On the native-size DS panels, handing off 192 scanlines on every
    // frame can cost more scheduling work than drawing them inline.
    setenv("NDS_GPU2D_THREADED","0",1);
    setenv("NDS_GPU2D_ADAPTIVE_WORKERS","0",1);
    std::string root;
    for(int i=1;i+1<argc;++i)if(std::string(argv[i])=="--rom") {
        std::string path=argv[i+1];root=path.substr(0,path.find_last_of('/'));break;
    }
    if(!root.empty()) {
        chdir(root.c_str());mkdir("bios",0700);mkdir("states",0700);
        std::string log=root+"/runtime.log";
        std::freopen(log.c_str(),"w",stderr);
        setvbuf(stderr,nullptr,_IOLBF,0);
    }
    Run task{argc,argv};pthread_attr_t attributes;pthread_attr_init(&attributes);
    pthread_attr_setstacksize(&attributes,32u*1024u*1024u);
    pthread_t thread;int error=pthread_create(&thread,&attributes,run,&task);pthread_attr_destroy(&attributes);
    if(error){std::fprintf(stderr,"Could not start game thread: %d\n",error);return 1;}
    pthread_join(thread,nullptr);std::fprintf(stderr,"[mobile-exit] status=%d\n",task.result);return task.result;
}
