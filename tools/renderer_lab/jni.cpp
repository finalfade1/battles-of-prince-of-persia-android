#include "lab.h"
#include <jni.h>
#include <exception>
extern "C" JNIEXPORT jstring JNICALL
Java_org_finalfade_ndsrecovery032_MainActivity_runNative(JNIEnv* env,jclass,jint trials) {
    try {
        const auto report=run_renderer_lab(trials);
        return env->NewStringUTF(report.c_str());
    } catch(const std::exception& e) {
        return env->NewStringUTF(e.what());
    } catch(...) {
        return env->NewStringUTF("FAIL: native exception");
    }
}
