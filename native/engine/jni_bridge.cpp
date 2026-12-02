// JNI surface (specs/001-chromatic-tuner/contracts/jni-bridge.md). Kotlin side:
// com.guitartrainer.nativebridge.NativeBridge, wrapped by NativeTuner.
//
// All functions run on the main thread except readLatest, which also runs on the main thread
// but once per display frame. None runs on the audio callback.
#include <jni.h>

#include "audio_engine.h"

using gt::engine::AudioEngine;

namespace {

AudioEngine* engineFrom(jlong handle) { return reinterpret_cast<AudioEngine*>(handle); }

constexpr jsize kReadingLongs = 8;
constexpr jsize kReadingFloats = 4;
constexpr jsize kStatusInts = 8;

}  // namespace

extern "C" JNIEXPORT jlong JNICALL
Java_com_guitartrainer_nativebridge_NativeBridge_create(JNIEnv*, jclass) {
    return reinterpret_cast<jlong>(new AudioEngine());
}

extern "C" JNIEXPORT jint JNICALL
Java_com_guitartrainer_nativebridge_NativeBridge_start(JNIEnv*, jclass, jlong handle,
                                                       jboolean measure) {
    if (handle == 0) return gt::engine::kStartOpenFailed;
    return engineFrom(handle)->start(measure == JNI_TRUE);
}

extern "C" JNIEXPORT void JNICALL
Java_com_guitartrainer_nativebridge_NativeBridge_stop(JNIEnv*, jclass, jlong handle) {
    if (handle != 0) engineFrom(handle)->stop();
}

extern "C" JNIEXPORT void JNICALL
Java_com_guitartrainer_nativebridge_NativeBridge_destroy(JNIEnv*, jclass, jlong handle) {
    // The Kotlin facade guarantees a handle is destroyed at most once.
    delete engineFrom(handle);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_guitartrainer_nativebridge_NativeBridge_readLatest(JNIEnv* env, jclass, jlong handle,
                                                            jlongArray out, jfloatArray outF) {
    if (handle == 0 || out == nullptr || outF == nullptr) return JNI_FALSE;
    if (env->GetArrayLength(out) < kReadingLongs || env->GetArrayLength(outF) < kReadingFloats) {
        return JNI_FALSE;
    }

    gt::dsp::PitchReading r;
    const bool changed = engineFrom(handle)->readLatest(r);

    // Latency stamps (indices 4..6) are filled by the measurement task (T040).
    const jlong longs[kReadingLongs] = {
        static_cast<jlong>(r.seq), r.state, r.midiNote, static_cast<jlong>(r.onsetId), 0, 0, 0, r.string};
    const jfloat floats[kReadingFloats] = {r.frequencyHz, r.cents, r.clarity, 0.0f};
    env->SetLongArrayRegion(out, 0, kReadingLongs, longs);
    env->SetFloatArrayRegion(outF, 0, kReadingFloats, floats);
    return changed ? JNI_TRUE : JNI_FALSE;
}

// out: [0] state (0 stopped, 1 running, 2 unavailable), [1] input path (0 none, 1 exclusive,
// 2 shared), [2] xruns, [3] sample rate, [4] burst frames, [5] samples dropped because the
// analysis thread fell behind, [6] last failed open (oboe::Result), [7] locked string (0 = automatic).
extern "C" JNIEXPORT void JNICALL
Java_com_guitartrainer_nativebridge_NativeBridge_status(JNIEnv* env, jclass, jlong handle,
                                                        jintArray out) {
    if (handle == 0 || out == nullptr || env->GetArrayLength(out) < kStatusInts) return;
    const gt::engine::EngineStatus s = engineFrom(handle)->status();
    const jint ints[kStatusInts] = {s.state,
                                    static_cast<jint>(s.input.path),
                                    s.input.xruns,
                                    s.input.sampleRate,
                                    s.input.burstFrames,
                                    s.input.ringOverflows,
                                    s.input.lastOpenError,
                                    s.lockedString};
    env->SetIntArrayRegion(out, 0, kStatusInts, ints);
}

extern "C" JNIEXPORT void JNICALL
Java_com_guitartrainer_nativebridge_NativeBridge_setLockedString(JNIEnv*, jclass, jlong handle,
                                                                 jint string) {
    if (handle != 0) engineFrom(handle)->setLockedString(string);
}

#if defined(GT_ENABLE_RECORDING)
// Debug builds only (contracts/jni-bridge.md). Returns 0 on success, 1 when not running or not
// recording, 2 when the file could not be written.
extern "C" JNIEXPORT jint JNICALL
Java_com_guitartrainer_nativebridge_NativeBridge_startRecording(JNIEnv* env, jclass, jlong handle,
                                                                jstring path) {
    if (handle == 0 || path == nullptr) return 1;
    const char* chars = env->GetStringUTFChars(path, nullptr);
    const int result = engineFrom(handle)->startRecording(chars);
    env->ReleaseStringUTFChars(path, chars);
    return result;
}

extern "C" JNIEXPORT jint JNICALL
Java_com_guitartrainer_nativebridge_NativeBridge_stopRecording(JNIEnv*, jclass, jlong handle) {
    return handle == 0 ? 1 : engineFrom(handle)->stopRecording();
}
#endif
