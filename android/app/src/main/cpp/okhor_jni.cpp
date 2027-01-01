#include <jni.h>
#include <android/log.h>
#include <dlfcn.h>
#include <stddef.h>
#include <stdint.h>

#include <string>
#include <vector>

namespace {

constexpr const char* kLogTag = "OkhorJNI";

using VersionFn = uint32_t (*)();
using SessionNewFn = uint64_t (*)(const uint8_t*, size_t);
using FreeFn = void (*)(uint64_t);
using FeedFn = int32_t (*)(uint64_t, const uint8_t*, size_t);
using HandleFn = int32_t (*)(uint64_t);
using CommitFn = int32_t (*)(uint64_t, uint64_t, uint8_t*, size_t);
using OutputFn = int32_t (*)(uint64_t, uint8_t*, size_t);
using CandidateFn = int32_t (*)(uint64_t, uint64_t, uint8_t*, size_t);
using CountFn = int32_t (*)(uint64_t);
using LayoutFn = int32_t (*)(uint64_t, const uint8_t*, size_t);
using LearnFn = int32_t (*)(uint64_t, const uint8_t*, size_t, const uint8_t*, size_t);
using ImportFn = int32_t (*)(uint64_t, const uint8_t*, size_t);
using ThreadEnterFn = int32_t (*)();
using ThreadLeaveFn = void (*)();

struct Abi {
    VersionFn version = nullptr;
    SessionNewFn sessionNew = nullptr;
    FreeFn free = nullptr;
    FeedFn feed = nullptr;
    HandleFn backspace = nullptr;
    CommitFn commit = nullptr;
    OutputFn input = nullptr;
    OutputFn composition = nullptr;
    CountFn candidateCount = nullptr;
    CandidateFn candidate = nullptr;
    LayoutFn setLayout = nullptr;
    LearnFn learn = nullptr;
    OutputFn userdictExport = nullptr;
    ImportFn userdictImport = nullptr;
    HandleFn reset = nullptr;
    ThreadEnterFn threadEnter = nullptr;
    ThreadLeaveFn threadLeave = nullptr;
};

Abi abi;
void* library = nullptr;
bool ready = false;

template <typename T>
bool loadSymbol(T& destination, const char* name) {
    destination = reinterpret_cast<T>(dlsym(library, name));
    return destination != nullptr;
}

bool loadAbi() {
    if (ready) return true;
    library = dlopen("libokhor.so", RTLD_NOW | RTLD_LOCAL);
    if (library == nullptr) {
        __android_log_print(ANDROID_LOG_WARN, kLogTag, "libokhor.so unavailable: %s", dlerror());
        return false;
    }

    const bool loaded =
        loadSymbol(abi.version, "okhor_abi_version") &&
        loadSymbol(abi.sessionNew, "okhor_session_new") &&
        loadSymbol(abi.free, "okhor_free") &&
        loadSymbol(abi.feed, "okhor_feed") &&
        loadSymbol(abi.backspace, "okhor_backspace") &&
        loadSymbol(abi.commit, "okhor_commit") &&
        loadSymbol(abi.input, "okhor_input") &&
        loadSymbol(abi.composition, "okhor_composition") &&
        loadSymbol(abi.candidateCount, "okhor_candidate_count") &&
        loadSymbol(abi.candidate, "okhor_candidate") &&
        loadSymbol(abi.setLayout, "okhor_set_layout") &&
        loadSymbol(abi.learn, "okhor_learn") &&
        loadSymbol(abi.userdictExport, "okhor_userdict_export") &&
        loadSymbol(abi.userdictImport, "okhor_userdict_import") &&
        loadSymbol(abi.reset, "okhor_reset") &&
        loadSymbol(abi.threadEnter, "blood_thread_enter") &&
        loadSymbol(abi.threadLeave, "blood_thread_leave");
    const bool entered = loaded && abi.threadEnter() == 0;
    if (!entered || abi.version() != 1) {
        if (entered) abi.threadLeave();
        __android_log_print(ANDROID_LOG_WARN, kLogTag, "libokhor.so does not expose the Okhor ABI v1");
        dlclose(library);
        library = nullptr;
        abi = Abi{};
        return false;
    }
    ready = true;
    return true;
}

void shutdownAbi() {
    if (library == nullptr) return;
    if (ready && abi.threadLeave != nullptr) abi.threadLeave();
    dlclose(library);
    library = nullptr;
    ready = false;
    abi = Abi{};
}

uint64_t nativeHandle(jlong handle) {
    return static_cast<uint64_t>(handle);
}

void appendUtf8(std::string& output, uint32_t codePoint) {
    if (codePoint <= 0x7f) {
        output.push_back(static_cast<char>(codePoint));
    } else if (codePoint <= 0x7ff) {
        output.push_back(static_cast<char>(0xc0 | (codePoint >> 6)));
        output.push_back(static_cast<char>(0x80 | (codePoint & 0x3f)));
    } else if (codePoint <= 0xffff) {
        output.push_back(static_cast<char>(0xe0 | (codePoint >> 12)));
        output.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3f)));
        output.push_back(static_cast<char>(0x80 | (codePoint & 0x3f)));
    } else {
        output.push_back(static_cast<char>(0xf0 | (codePoint >> 18)));
        output.push_back(static_cast<char>(0x80 | ((codePoint >> 12) & 0x3f)));
        output.push_back(static_cast<char>(0x80 | ((codePoint >> 6) & 0x3f)));
        output.push_back(static_cast<char>(0x80 | (codePoint & 0x3f)));
    }
}

std::string toUtf8(JNIEnv* env, jstring value) {
    if (value == nullptr) return {};
    const jsize length = env->GetStringLength(value);
    const jchar* chars = env->GetStringChars(value, nullptr);
    if (chars == nullptr) return {};

    std::string output;
    for (jsize i = 0; i < length; ++i) {
        uint32_t codePoint = chars[i];
        if (codePoint >= 0xd800 && codePoint <= 0xdbff && i + 1 < length) {
            const uint32_t low = chars[i + 1];
            if (low >= 0xdc00 && low <= 0xdfff) {
                codePoint = 0x10000 + ((codePoint - 0xd800) << 10) + (low - 0xdc00);
                ++i;
            }
        }
        if (codePoint >= 0xd800 && codePoint <= 0xdfff) codePoint = 0xfffd;
        appendUtf8(output, codePoint);
    }
    env->ReleaseStringChars(value, chars);
    return output;
}

jstring toJString(JNIEnv* env, const std::string& bytes) {
    std::vector<jchar> output;
    size_t index = 0;
    while (index < bytes.size()) {
        const uint8_t first = static_cast<uint8_t>(bytes[index++]);
        uint32_t codePoint = 0xfffd;
        int continuationCount = 0;
        if (first < 0x80) {
            codePoint = first;
        } else if ((first & 0xe0) == 0xc0) {
            codePoint = first & 0x1f;
            continuationCount = 1;
        } else if ((first & 0xf0) == 0xe0) {
            codePoint = first & 0x0f;
            continuationCount = 2;
        } else if ((first & 0xf8) == 0xf0) {
            codePoint = first & 0x07;
            continuationCount = 3;
        }

        bool valid = continuationCount > 0 || first < 0x80;
        for (int i = 0; valid && i < continuationCount; ++i) {
            if (index >= bytes.size()) {
                valid = false;
                break;
            }
            const uint8_t next = static_cast<uint8_t>(bytes[index++]);
            if ((next & 0xc0) != 0x80) {
                valid = false;
                break;
            }
            codePoint = (codePoint << 6) | (next & 0x3f);
        }
        if (!valid || codePoint > 0x10ffff ||
            (codePoint >= 0xd800 && codePoint <= 0xdfff)) {
            codePoint = 0xfffd;
        }

        if (codePoint <= 0xffff) {
            output.push_back(static_cast<jchar>(codePoint));
        } else {
            codePoint -= 0x10000;
            output.push_back(static_cast<jchar>(0xd800 + (codePoint >> 10)));
            output.push_back(static_cast<jchar>(0xdc00 + (codePoint & 0x3ff)));
        }
    }
    if (output.empty()) {
        jchar empty = 0;
        return env->NewString(&empty, 0);
    }
    return env->NewString(output.data(), static_cast<jsize>(output.size()));
}

template <typename Fn>
jstring copyOut(JNIEnv* env, Fn fn) {
    size_t capacity = 4096;
    for (int attempt = 0; attempt < 4; ++attempt) {
        std::vector<uint8_t> buffer(capacity);
        const int32_t needed = fn(buffer.data(), buffer.size());
        if (needed < 0) return nullptr;
        const size_t length = static_cast<size_t>(needed);
        if (length < buffer.size()) {
            return toJString(env, std::string(
                reinterpret_cast<const char*>(buffer.data()), length));
        }
        capacity = length + 1;
    }
    return nullptr;
}

const uint8_t* bytesOf(const std::string& value) {
    return reinterpret_cast<const uint8_t*>(value.data());
}

}  // namespace

extern "C" {

JNIEXPORT jboolean JNICALL
Java_com_okhor_android_OkhorNative_nativeAvailable(JNIEnv*, jobject) {
    return loadAbi() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jint JNICALL
Java_com_okhor_android_OkhorNative_abiVersion(JNIEnv*, jobject) {
    return loadAbi() ? static_cast<jint>(abi.version()) : -1;
}

JNIEXPORT jlong JNICALL
Java_com_okhor_android_OkhorNative_sessionNew(JNIEnv* env, jobject, jstring layout) {
    if (!loadAbi()) return 0;
    const std::string name = toUtf8(env, layout);
    return static_cast<jlong>(abi.sessionNew(bytesOf(name), name.size()));
}

JNIEXPORT void JNICALL
Java_com_okhor_android_OkhorNative_free(JNIEnv*, jobject, jlong handle) {
    if (library != nullptr && abi.free != nullptr) abi.free(nativeHandle(handle));
}

JNIEXPORT jint JNICALL
Java_com_okhor_android_OkhorNative_feed(JNIEnv* env, jobject, jlong handle, jstring text) {
    if (!loadAbi()) return -1;
    const std::string value = toUtf8(env, text);
    return abi.feed(nativeHandle(handle), bytesOf(value), value.size());
}

JNIEXPORT jint JNICALL
Java_com_okhor_android_OkhorNative_backspace(JNIEnv*, jobject, jlong handle) {
    return loadAbi() ? abi.backspace(nativeHandle(handle)) : -1;
}

JNIEXPORT jstring JNICALL
Java_com_okhor_android_OkhorNative_commit(JNIEnv* env, jobject, jlong handle, jlong index) {
    if (!loadAbi()) return nullptr;
    const uint64_t h = nativeHandle(handle);
    const uint64_t i = static_cast<uint64_t>(index);
    return copyOut(env, [&](uint8_t* out, size_t length) {
        return abi.commit(h, i, out, length);
    });
}

JNIEXPORT jstring JNICALL
Java_com_okhor_android_OkhorNative_input(JNIEnv* env, jobject, jlong handle) {
    if (!loadAbi()) return nullptr;
    const uint64_t h = nativeHandle(handle);
    return copyOut(env, [&](uint8_t* out, size_t length) {
        return abi.input(h, out, length);
    });
}

JNIEXPORT jstring JNICALL
Java_com_okhor_android_OkhorNative_composition(JNIEnv* env, jobject, jlong handle) {
    if (!loadAbi()) return nullptr;
    const uint64_t h = nativeHandle(handle);
    return copyOut(env, [&](uint8_t* out, size_t length) {
        return abi.composition(h, out, length);
    });
}

JNIEXPORT jint JNICALL
Java_com_okhor_android_OkhorNative_candidateCount(JNIEnv*, jobject, jlong handle) {
    return loadAbi() ? abi.candidateCount(nativeHandle(handle)) : -1;
}

JNIEXPORT jstring JNICALL
Java_com_okhor_android_OkhorNative_candidate(JNIEnv* env, jobject, jlong handle, jlong index) {
    if (!loadAbi()) return nullptr;
    const uint64_t h = nativeHandle(handle);
    const uint64_t i = static_cast<uint64_t>(index);
    return copyOut(env, [&](uint8_t* out, size_t length) {
        return abi.candidate(h, i, out, length);
    });
}

JNIEXPORT jint JNICALL
Java_com_okhor_android_OkhorNative_setLayout(JNIEnv* env, jobject, jlong handle, jstring layout) {
    if (!loadAbi()) return -1;
    const std::string name = toUtf8(env, layout);
    return abi.setLayout(nativeHandle(handle), bytesOf(name), name.size());
}

JNIEXPORT jint JNICALL
Java_com_okhor_android_OkhorNative_learn(
    JNIEnv* env, jobject, jlong handle, jstring typed, jstring bangla) {
    if (!loadAbi()) return -1;
    const std::string typedText = toUtf8(env, typed);
    const std::string banglaText = toUtf8(env, bangla);
    return abi.learn(
        nativeHandle(handle), bytesOf(typedText), typedText.size(),
        bytesOf(banglaText), banglaText.size());
}

JNIEXPORT jstring JNICALL
Java_com_okhor_android_OkhorNative_userdictExport(JNIEnv* env, jobject, jlong handle) {
    if (!loadAbi()) return nullptr;
    const uint64_t h = nativeHandle(handle);
    return copyOut(env, [&](uint8_t* out, size_t length) {
        return abi.userdictExport(h, out, length);
    });
}

JNIEXPORT jint JNICALL
Java_com_okhor_android_OkhorNative_userdictImport(
    JNIEnv* env, jobject, jlong handle, jstring data) {
    if (!loadAbi()) return -1;
    const std::string value = toUtf8(env, data);
    return abi.userdictImport(nativeHandle(handle), bytesOf(value), value.size());
}

JNIEXPORT jint JNICALL
Java_com_okhor_android_OkhorNative_reset(JNIEnv*, jobject, jlong handle) {
    return loadAbi() ? abi.reset(nativeHandle(handle)) : -1;
}

JNIEXPORT void JNICALL
Java_com_okhor_android_OkhorNative_shutdownNative(JNIEnv*, jobject) {
    shutdownAbi();
}

}  // extern "C"
