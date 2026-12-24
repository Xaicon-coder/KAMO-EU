#include "kamo_android.h"

#include <SDL_misc.h>
#include <SDL_system.h>
#include <jni.h>

#include <cstdint>
#include <cstdio>
#include <vector>

namespace kamo::android {
namespace {

constexpr const char* kClass = "com.xaicon.kamoeu.KamoAndroid";
constexpr const char* kNoJava = "Android did not answer";

// This thread's Java environment, the app's activity and KamoAndroid, for the length of one call.
// Local references are released together: KAMO's own threads never return to Java, which would.
class Java {
public:
    Java() : env(static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv())) {
        if (!env || env->PushLocalFrame(32) != 0) { env = nullptr; return; }
        activity = static_cast<jobject>(SDL_AndroidGetActivity());
        if (!activity) return;
        // A native thread's FindClass only sees Android's own classes: ask the app's loader.
        const jmethodID get_loader = env->GetMethodID(env->GetObjectClass(activity), "getClassLoader",
                                                      "()Ljava/lang/ClassLoader;");
        const jobject loader = get_loader ? env->CallObjectMethod(activity, get_loader) : nullptr;
        if (failed() || !loader) return;
        const jmethodID load = env->GetMethodID(env->GetObjectClass(loader), "loadClass",
                                                "(Ljava/lang/String;)Ljava/lang/Class;");
        const jstring name = env->NewStringUTF(kClass);
        const auto found = load && name ? static_cast<jclass>(env->CallObjectMethod(loader, load, name)) : nullptr;
        if (!failed()) type = found;
    }
    ~Java() {
        if (!env) return;
        failed();
        env->PopLocalFrame(nullptr);
    }
    Java(const Java&) = delete;
    Java& operator=(const Java&) = delete;

    explicit operator bool() const { return type != nullptr; }

    // Clears and reports an exception, so the next call is allowed.
    bool failed() {
        if (!env->ExceptionCheck()) return false;
        env->ExceptionDescribe();
        env->ExceptionClear();
        return true;
    }
    jmethodID method(const char* name, const char* signature) {
        const jmethodID id = env->GetStaticMethodID(type, name, signature);
        return failed() ? nullptr : id;
    }
    std::string text(jobject value) {
        if (!value) return {};
        const auto string = static_cast<jstring>(value);
        const char* chars = env->GetStringUTFChars(string, nullptr);
        std::string out = chars ? chars : "";
        if (chars) env->ReleaseStringUTFChars(string, chars);
        return out;
    }

    JNIEnv* env = nullptr;
    jobject activity = nullptr;
    jclass type = nullptr;
};

}  // namespace

bool http_get(const std::string& url, std::string* out, std::ofstream* file, std::atomic<int>* progress,
              std::string* error) {
    *error = kNoJava;
    Java java;
    if (!java) return false;
    JNIEnv* env = java.env;
    const jmethodID open = java.method("open", "(Ljava/lang/String;)Lcom/xaicon/kamoeu/KamoAndroid$Download;");
    if (!open) return false;
    const jobject download = env->CallStaticObjectMethod(java.type, open, env->NewStringUTF(url.c_str()));
    if (java.failed() || !download) return false;
    const jclass type = env->GetObjectClass(download);
    const jfieldID error_field = env->GetFieldID(type, "error", "Ljava/lang/String;");
    const jfieldID length_field = env->GetFieldID(type, "length", "J");
    const jmethodID read = env->GetMethodID(type, "read", "([B)I");
    const jmethodID close = env->GetMethodID(type, "close", "()V");
    constexpr jsize kBuffer = 1 << 16;
    const jbyteArray bytes = env->NewByteArray(kBuffer);
    if (java.failed() || !bytes) return false;

    std::string problem = java.text(env->GetObjectField(download, error_field));
    const std::int64_t total = env->GetLongField(download, length_field);  // -1 when not known
    std::int64_t received = 0;
    std::vector<char> buffer(kBuffer);
    while (problem.empty()) {
        const jint count = env->CallIntMethod(download, read, bytes);
        if (java.failed() || count < -1) { problem = "download interrupted"; break; }
        if (count < 0) break;
        env->GetByteArrayRegion(bytes, 0, count, reinterpret_cast<jbyte*>(buffer.data()));
        if (out) out->append(buffer.data(), std::size_t(count));
        if (file && !file->write(buffer.data(), count)) { problem = "cannot write"; break; }
        received += count;
        if (progress && total > 0) progress->store(int(received * 100 / total));
    }
    if (problem.empty() && total >= 0 && received != total) problem = "incomplete download";
    env->CallVoidMethod(download, close);
    java.failed();
    *error = problem;
    return problem.empty();
}

std::string sha256_file(const std::filesystem::path& path) {
    Java java;
    if (!java) return {};
    const jmethodID hash = java.method("sha256", "(Ljava/lang/String;)Ljava/lang/String;");
    if (!hash) return {};
    const jobject hex = java.env->CallStaticObjectMethod(java.type, hash, java.env->NewStringUTF(path.c_str()));
    return java.failed() ? std::string() : java.text(hex);
}

bool metered_network() {
    Java java;
    if (!java) return true;
    const jmethodID metered = java.method("metered", "(Landroid/content/Context;)Z");
    if (!metered) return true;
    const bool answer = java.env->CallStaticBooleanMethod(java.type, metered, java.activity);
    return java.failed() || answer;
}

namespace {
std::atomic<bool> g_no_java{false};  // the installer could not even be asked

void call(const char* name) {
    Java java;
    if (!java) return;
    if (const jmethodID id = java.method(name, "(Landroid/content/Context;)V"))
        java.env->CallStaticVoidMethod(java.type, id, java.activity);
}
}  // namespace

void reset_install() {
    g_no_java = false;
    call("resetInstall");
}

void install_package(const std::filesystem::path& apk) {
    Java java;
    const jmethodID install =
        java ? java.method("install", "(Landroid/content/Context;Ljava/lang/String;)V") : nullptr;
    if (install)
        java.env->CallStaticVoidMethod(java.type, install, java.activity, java.env->NewStringUTF(apk.c_str()));
    if (!install || java.failed()) g_no_java = true;
}

Install install_state(std::string* error) {
    if (g_no_java) { *error = kNoJava; return Install::Failed; }
    Java java;
    const jmethodID answer = java ? java.method("installAnswer", "()Ljava/lang/String;") : nullptr;
    if (!answer) { *error = kNoJava; return Install::Failed; }
    // null while there is no answer, "" when the player said no, otherwise what went wrong.
    const jobject text = java.env->CallStaticObjectMethod(java.type, answer);
    if (java.failed() || !text) return Install::Waiting;
    *error = java.text(text);
    return error->empty() ? Install::Declined : Install::Failed;
}

void abandon_install() { call("abandonInstall"); }

void open_url(const char* url) {
    if (SDL_OpenURL(url) != 0) std::fprintf(stderr, "KAMO: cannot open %s: %s\n", url, SDL_GetError());
}

}  // namespace kamo::android
