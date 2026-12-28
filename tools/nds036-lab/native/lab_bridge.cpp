#include <jni.h>
#include <SDL.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <fcntl.h>
extern "C" int SDL_main(int,char**);
extern "C" const char* nds_generic_runtime_renderer_revision();
namespace {
std::atomic<bool> active{false};
char result_path[1024]{};
void write_result(int rc) {
    FILE* f=std::fopen(result_path,"w");
    if (f) { std::fprintf(f,"runtime_exit=%d\n",rc); std::fclose(f); }
}
}
extern "C" JNIEXPORT jboolean JNICALL
Java_org_finalfade_nds036lab_RunActivity_nativePrepare(JNIEnv* env,jclass,jstring dir) {
    const char* s=env->GetStringUTFChars(dir,nullptr);
    if (!s) return JNI_FALSE;
    char log[1024];
    int l=std::snprintf(log,sizeof(log),"%s/runtime.log",s);
    int r=std::snprintf(result_path,sizeof(result_path),"%s/exit.txt",s);
    int cwd=chdir(s);
    env->ReleaseStringUTFChars(dir,s);
    if (cwd!=0||l<0||r<0||l>=(int)sizeof(log)||r>=(int)sizeof(result_path)) return JNI_FALSE;
    int fd=open(log,O_WRONLY|O_CREAT|O_TRUNC|O_CLOEXEC,0600);
    if(fd<0) return JNI_FALSE;
    if(dup2(fd,STDOUT_FILENO)<0||dup2(fd,STDERR_FILENO)<0){close(fd);return JNI_FALSE;}
    close(fd);
    std::setvbuf(stdout,nullptr,_IONBF,0);
    std::setvbuf(stderr,nullptr,_IONBF,0);
    setenv("NDS_FRONTEND_STATS","1",1);
    setenv("NDS_FRONTEND_MAX_FRAMES","2400",1);
    // The test records underruns; don't turn a measured fault into a startup abort.
    setenv("NDS_HOSTPROF","off",1);
    std::fprintf(stderr,"[lab] linked renderer=%s\n",nds_generic_runtime_renderer_revision());
    return JNI_TRUE;
}
extern "C" __attribute__((visibility("default"))) int lab_main(int argc,char** argv) {
    active.store(true,std::memory_order_release);
    const int rc=SDL_main(argc,argv);
    active.store(false,std::memory_order_release);
    std::fprintf(stderr,"[lab] runtime_exit=%d\n",rc);
    write_result(rc);
    return rc;
}
extern "C" JNIEXPORT jboolean JNICALL
Java_org_finalfade_nds036lab_RunActivity_nativeCommand(JNIEnv*,jclass,jint command) {
    if (!active.load(std::memory_order_acquire)||!(SDL_WasInit(SDL_INIT_EVENTS)&SDL_INIT_EVENTS)) return JNI_FALSE;
    SDL_Event event{};
    if(command==3) { event.type=SDL_QUIT; return SDL_PushEvent(&event)==1; }
    if(command!=1&&command!=2) return JNI_FALSE;
    event.type=SDL_KEYDOWN;
    event.key.state=SDL_PRESSED;
    event.key.keysym.scancode=SDL_SCANCODE_F1;
    event.key.keysym.sym=SDLK_F1;
    event.key.keysym.mod=command==1?KMOD_SHIFT:KMOD_NONE;
    if(SDL_PushEvent(&event)!=1) return JNI_FALSE;
    event.type=SDL_KEYUP;
    event.key.state=SDL_RELEASED;
    (void)SDL_PushEvent(&event);
    std::fprintf(stderr,"[lab] requested slot1 %s\n",command==1?"save":"load");
    return JNI_TRUE;
}
