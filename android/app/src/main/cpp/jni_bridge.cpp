#include <jni.h>

#include <android/log.h>

#include <mutex>
#include <string>
#include <vector>

#include "hind/EngineSession.h"
#include "hind/Log.h"
#include "hind/Version.h"
#include "hind/editor/EditorApi.h"

// جسر JNI رفيع: كل المنطق في EngineSession/EditorApi (مختبر على الحاسوب).
namespace {
std::mutex g_mutex;
hind::EngineSession g_session;

std::string toStd(JNIEnv* env, jstring s) {
    if (!s) return {};
    const char* c = env->GetStringUTFChars(s, nullptr);
    std::string r(c ? c : "");
    if (c) env->ReleaseStringUTFChars(s, c);
    return r;
}
}  // namespace

extern "C" {

JNIEXPORT jstring JNICALL Java_com_hindgame_engine_HindNative_version(JNIEnv* env, jclass) {
    return env->NewStringUTF((std::string(HIND_ENGINE_NAME) + " " + HIND_ENGINE_VERSION).c_str());
}

// أمر JSON -> نتيجة JSON (انظر EditorApi)
JNIEXPORT jstring JNICALL Java_com_hindgame_engine_HindNative_call(JNIEnv* env, jclass, jstring cmd, jstring args) {
    std::lock_guard<std::mutex> l(g_mutex);
    hind::EditorApi api(g_session);
    return env->NewStringUTF(api.call(toStd(env, cmd), toStd(env, args)).c_str());
}

JNIEXPORT jfloatArray JNICALL Java_com_hindgame_engine_HindNative_renderLines(JNIEnv* env, jclass, jfloat w, jfloat h) {
    std::lock_guard<std::mutex> l(g_mutex);
    hind::EditorApi api(g_session);
    std::vector<float> v = api.renderLines(w, h);
    jfloatArray arr = env->NewFloatArray(static_cast<jsize>(v.size()));
    if (arr && !v.empty()) env->SetFloatArrayRegion(arr, 0, static_cast<jsize>(v.size()), v.data());
    return arr;
}

JNIEXPORT jint JNI_OnLoad(JavaVM*, void*) {
    hind::Log::setSink([](const hind::LogEntry& e) {
        int prio = e.level == hind::LogLevel::Error ? ANDROID_LOG_ERROR
                 : e.level == hind::LogLevel::Warning ? ANDROID_LOG_WARN : ANDROID_LOG_INFO;
        __android_log_write(prio, "HindEngine", e.message.c_str());
    });
    return JNI_VERSION_1_6;
}

}  // extern "C"
