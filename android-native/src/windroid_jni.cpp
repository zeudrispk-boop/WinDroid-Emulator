#include <jni.h>
#include <android/log.h>

#include "emulator_engine.hpp"
#include "host_detector.hpp"
#include "qemu_img_wrapper.hpp"

#include <memory>
#include <mutex>
#include <string>

#define LOG_TAG "WinDroidJNI"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace {

JavaVM* gJvm = nullptr;
std::unique_ptr<windroid::EmulatorEngine> gEngine;
std::mutex gCallbackMu;
jobject gCallbackObj = nullptr;

std::string jstringToStd(JNIEnv* env, jstring jstr) {
    if (!jstr) return "";
    const char* chars = env->GetStringUTFChars(jstr, nullptr);
    if (!chars) return "";
    std::string out(chars);
    env->ReleaseStringUTFChars(jstr, chars);
    return out;
}

void dispatchStateToKotlin(windroid::VmState state, const std::string& msg) {
    std::lock_guard<std::mutex> lock(gCallbackMu);
    if (!gJvm || !gCallbackObj) return;

    JNIEnv* env = nullptr;
    bool attached = false;
    if (gJvm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
        if (gJvm->AttachCurrentThread(&env, nullptr) != JNI_OK) {
            return;
        }
        attached = true;
    }

    jclass cls = env->GetObjectClass(gCallbackObj);
    if (cls) {
        jmethodID mid = env->GetMethodID(cls, "onVmStateChanged", "(ILjava/lang/String;)V");
        if (mid) {
            jstring jmsg = env->NewStringUTF(msg.c_str());
            env->CallVoidMethod(gCallbackObj, mid, static_cast<jint>(state), jmsg);
            if (jmsg) env->DeleteLocalRef(jmsg);
        }
        env->DeleteLocalRef(cls);
    }

    if (attached) {
        gJvm->DetachCurrentThread();
    }
}

void dispatchLogToKotlin(const std::string& line) {
    LOGI("%s", line.c_str());
    std::lock_guard<std::mutex> lock(gCallbackMu);
    if (!gJvm || !gCallbackObj) return;

    JNIEnv* env = nullptr;
    bool attached = false;
    if (gJvm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK) {
        if (gJvm->AttachCurrentThread(&env, nullptr) != JNI_OK) {
            return;
        }
        attached = true;
    }

    jclass cls = env->GetObjectClass(gCallbackObj);
    if (cls) {
        jmethodID mid = env->GetMethodID(cls, "onEngineLog", "(Ljava/lang/String;)V");
        if (mid) {
            jstring jline = env->NewStringUTF(line.c_str());
            env->CallVoidMethod(gCallbackObj, mid, jline);
            if (jline) env->DeleteLocalRef(jline);
        }
        env->DeleteLocalRef(cls);
    }

    if (attached) {
        gJvm->DetachCurrentThread();
    }
}

windroid::EmulatorEngine& getEngine() {
    if (!gEngine) {
        gEngine = std::make_unique<windroid::EmulatorEngine>();
        gEngine->setStateCallback(dispatchStateToKotlin);
        gEngine->setLogCallback(dispatchLogToKotlin);
    }
    return *gEngine;
}

} // namespace

extern "C" {

JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* vm, void*) {
    gJvm = vm;
    return JNI_VERSION_1_6;
}

JNIEXPORT void JNICALL
Java_com_windroid_engine_NativeEngineBridge_nativeSetCallback(JNIEnv* env, jobject, jobject callback) {
    std::lock_guard<std::mutex> lock(gCallbackMu);
    if (gCallbackObj) {
        env->DeleteGlobalRef(gCallbackObj);
        gCallbackObj = nullptr;
    }
    if (callback) {
        gCallbackObj = env->NewGlobalRef(callback);
    }
}

JNIEXPORT jstring JNICALL
Java_com_windroid_engine_NativeEngineBridge_nativeDetectHostJson(JNIEnv* env, jobject) {
    auto host = windroid::HostDetector::detect();
    std::string json = "{"
        "\"hostArch\":\"" + host.hostArch + "\","
        "\"cpuCores\":" + std::to_string(host.cpuCores) + ","
        "\"totalRamMb\":" + std::to_string(host.totalRamMb) + ","
        "\"availableRamMb\":" + std::to_string(host.availableRamMb) + ","
        "\"recommendedMaxVmRamMb\":" + std::to_string(host.recommendedMaxVmRamMb) + ","
        "\"kvmAvailable\":" + std::string(host.kvmAvailable ? "true" : "false") + ","
        "\"kvmAccessible\":" + std::string(host.kvmAccessible ? "true" : "false") + ","
        "\"kvmDiagnostic\":\"" + host.kvmDiagnostic + "\""
        "}";
    return env->NewStringUTF(json.c_str());
}

JNIEXPORT jint JNICALL
Java_com_windroid_engine_NativeEngineBridge_nativeStartVm(
        JNIEnv* env,
        jobject,
        jstring vmId,
        jstring vmName,
        jint arch,
        jint bootMode,
        jint accelMode,
        jint cpuCores,
        jint ramMb,
        jstring isoPath,
        jboolean bootFromIso,
        jstring diskPath,
        jint diskFormat,
        jstring biosPath,
        jstring qmpSocketPath,
        jint vncDisplay,
        jstring qemuBinaryPath,
        jboolean enableNetwork,
        jboolean enableAudio) {
    windroid::VmConfig cfg;
    cfg.vmId = jstringToStd(env, vmId);
    cfg.vmName = jstringToStd(env, vmName);
    cfg.arch = static_cast<windroid::ArchType>(arch);
    cfg.bootMode = static_cast<windroid::BootMode>(bootMode);
    cfg.accelMode = static_cast<windroid::AccelMode>(accelMode);
    cfg.cpuCores = static_cast<uint32_t>(cpuCores);
    cfg.ramMb = static_cast<uint32_t>(ramMb);
    cfg.isoPath = jstringToStd(env, isoPath);
    cfg.bootFromIso = (bootFromIso == JNI_TRUE);
    cfg.biosFirmwarePath = jstringToStd(env, biosPath);
    cfg.qmpSocketPath = jstringToStd(env, qmpSocketPath);
    cfg.vncDisplay = static_cast<int>(vncDisplay);
    cfg.qemuBinaryOverride = jstringToStd(env, qemuBinaryPath);
    cfg.enableNetwork = (enableNetwork == JNI_TRUE);
    cfg.enableAudio = (enableAudio == JNI_TRUE);

    std::string dPath = jstringToStd(env, diskPath);
    if (!dPath.empty()) {
        windroid::VirtualDisk disk;
        disk.path = dPath;
        disk.format = static_cast<windroid::DiskFormat>(diskFormat);
        cfg.disks.push_back(disk);
    }

    auto res = getEngine().startVm(cfg);
    if (!res.ok) {
        LOGE("nativeStartVm failed: %s", res.message.c_str());
    }
    return res.ok ? 0 : res.errorCode;
}

JNIEXPORT jint JNICALL
Java_com_windroid_engine_NativeEngineBridge_nativePauseVm(JNIEnv*, jobject) {
    return getEngine().pauseVm().ok ? 0 : -1;
}

JNIEXPORT jint JNICALL
Java_com_windroid_engine_NativeEngineBridge_nativeResumeVm(JNIEnv*, jobject) {
    return getEngine().resumeVm().ok ? 0 : -1;
}

JNIEXPORT jint JNICALL
Java_com_windroid_engine_NativeEngineBridge_nativeResetVm(JNIEnv*, jobject) {
    return getEngine().resetVm().ok ? 0 : -1;
}

JNIEXPORT jint JNICALL
Java_com_windroid_engine_NativeEngineBridge_nativePowerdownVm(JNIEnv*, jobject) {
    return getEngine().powerdownVm().ok ? 0 : -1;
}

JNIEXPORT jint JNICALL
Java_com_windroid_engine_NativeEngineBridge_nativeForceStopVm(JNIEnv*, jobject) {
    return getEngine().forceStopVm().ok ? 0 : -1;
}

JNIEXPORT jint JNICALL
Java_com_windroid_engine_NativeEngineBridge_nativeSendCtrlAltDel(JNIEnv*, jobject) {
    return getEngine().sendCtrlAltDel().ok ? 0 : -1;
}

JNIEXPORT jint JNICALL
Java_com_windroid_engine_NativeEngineBridge_nativeCreateDisk(
        JNIEnv* env,
        jobject,
        jstring qemuImgPath,
        jstring outputPath,
        jlong sizeGb,
        jint diskFormat) {
    auto res = windroid::QemuImgWrapper::createDisk(
        jstringToStd(env, qemuImgPath),
        jstringToStd(env, outputPath),
        static_cast<uint64_t>(sizeGb),
        static_cast<windroid::DiskFormat>(diskFormat));
    return res.ok ? 0 : res.errorCode;
}

} // extern "C"
