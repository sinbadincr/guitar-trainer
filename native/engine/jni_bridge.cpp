// Placeholder JNI surface for the toolchain check (T010). T027 replaces it with the
// contract in specs/001-chromatic-tuner/contracts/jni-bridge.md.
#include <jni.h>

#include "gt/dsp/version.h"

extern "C" JNIEXPORT jstring JNICALL
Java_com_guitartrainer_MainActivity_nativeVersion(JNIEnv* env, jobject /* this */) {
    return env->NewStringUTF(gt::dsp::version());
}
