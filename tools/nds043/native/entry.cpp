// Generic one-fixture diagnostic entry; no title code or external cartridge import.
#include <jni.h>
#include <SDL.h>
#include "nds040_identity.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <fcntl.h>
extern int nds043_main(int,char**);
namespace {
std::atomic<bool> active{false};
char result_path[1024]{};
}
extern "C" JNIEXPORT jboolean JNICALL
Java_org_finalfade_nds043lab_RunnerActivity_nativePrepare(JNIEnv* env,jclass,jstring dir) {
    const char* s=env->GetStringUTFChars(dir,nullptr);
    if(!s)return JNI_FALSE;
    char log[1024];
    int l=std::snprintf(log,sizeof(log),"%s/runtime.log",s);
    int r=std::snprintf(result_path,sizeof(result_path),"%s/exit.txt",s);
    int cwd=chdir(s);
    env->ReleaseStringUTFChars(dir,s);
    if(cwd!=0||l<0||r<0||l>=(int)sizeof(log)||r>=(int)sizeof(result_path))return JNI_FALSE;
    int fd=open(log,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600);
    if(fd<0)return JNI_FALSE;
    if(dup2(fd,STDOUT_FILENO)<0||dup2(fd,STDERR_FILENO)<0){close(fd);return JNI_FALSE;}close(fd);
    std::setvbuf(stdout,nullptr,_IOLBF,0);std::setvbuf(stderr,nullptr,_IONBF,0);
    setenv("NDS_FRONTEND_STATS","1",1);
    setenv("NDS_FRONTEND_MAX_FRAMES","960",1);
    setenv("NDS_HOSTPROF","off",1);setenv("NDS_DEEP_TRACE","0",1);
    setenv("NDS_AB040","1",1);
    unsetenv("NDS_FRONTEND_REQUIRE_AUDIO");
    std::fprintf(stderr,"[nds043] variant=%s pair=%s renderer=%s\n",NDS040_VARIANT,NDS040_PAIR,NDS040_RENDERER);
    return JNI_TRUE;
}
extern "C" __attribute__((visibility("default"))) int SDL_main(int argc,char** argv) {
    if(!result_path[0]) return 2;
    active.store(true,std::memory_order_release);
    int rc=nds043_main(argc,argv);
    active.store(false,std::memory_order_release);
    std::fprintf(stderr,"[nds043] runtime_exit=%d\n",rc);
    char tmp[1100];std::snprintf(tmp,sizeof(tmp),"%s.tmp",result_path);
    if(FILE* f=std::fopen(tmp,"w")) {
        std::fprintf(f,"runtime_exit=%d\n",rc);
        if(std::fclose(f)==0)std::rename(tmp,result_path);
    }
    return rc;
}
extern "C" JNIEXPORT jboolean JNICALL
Java_org_finalfade_nds043lab_RunnerActivity_nativeStop(JNIEnv*,jclass) {
    if(!active.load(std::memory_order_acquire)||!(SDL_WasInit(SDL_INIT_EVENTS)&SDL_INIT_EVENTS))return JNI_FALSE;
    SDL_Event event{};event.type=SDL_QUIT;return SDL_PushEvent(&event)==1;
}
