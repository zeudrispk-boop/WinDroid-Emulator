package com.windroid.engine

import android.content.Context
import com.windroid.vm.HostCapabilities
import com.windroid.vm.VmConfig
import org.json.JSONObject
import java.io.File

interface EngineCallback {
    fun onVmStateChanged(stateCode: Int, message: String)
    fun onEngineLog(line: String)
}

object NativeEngineBridge {
    init {
        System.loadLibrary("windroid_jni")
    }

    external fun nativeSetCallback(callback: EngineCallback?)
    external fun nativeDetectHostJson(): String
    external fun nativeStartVm(
        vmId: String,
        vmName: String,
        arch: Int,
        bootMode: Int,
        accelMode: Int,
        cpuCores: Int,
        ramMb: Int,
        isoPath: String,
        bootFromIso: Boolean,
        diskPath: String,
        diskFormat: Int,
        biosPath: String,
        qmpSocketPath: String,
        vncDisplay: Int,
        qemuBinaryPath: String,
        enableNetwork: Boolean,
        enableAudio: Boolean
    ): Int

    external fun nativePauseVm(): Int
    external fun nativeResumeVm(): Int
    external fun nativeResetVm(): Int
    external fun nativePowerdownVm(): Int
    external fun nativeForceStopVm(): Int
    external fun nativeSendCtrlAltDel(): Int
    external fun nativeCreateDisk(
        qemuImgPath: String,
        outputPath: String,
        sizeGb: Long,
        diskFormat: Int
    ): Int

    fun detectHost(): HostCapabilities {
        val json = JSONObject(nativeDetectHostJson())
        return HostCapabilities(
            hostArch = json.optString("hostArch", "unknown"),
            cpuCores = json.optInt("cpuCores", 1),
            totalRamMb = json.optLong("totalRamMb", 0L),
            availableRamMb = json.optLong("availableRamMb", 0L),
            recommendedMaxVmRamMb = json.optLong("recommendedMaxVmRamMb", 1024L),
            kvmAvailable = json.optBoolean("kvmAvailable", false),
            kvmAccessible = json.optBoolean("kvmAccessible", false),
            kvmDiagnostic = json.optString("kvmDiagnostic", "")
        )
    }

    fun resolvePackagedQemuBinary(context: Context): String {
        val nativeLibDir = context.applicationInfo.nativeLibraryDir
        val packaged = File(nativeLibDir, "libqemu_system_x86_64.so")
        if (packaged.exists() && packaged.canExecute()) {
            return packaged.absolutePath
        }
        return ""
    }

    fun resolvePackagedQemuImg(context: Context): String {
        val nativeLibDir = context.applicationInfo.nativeLibraryDir
        val packaged = File(nativeLibDir, "libqemu_img.so")
        if (packaged.exists() && packaged.canExecute()) {
            return packaged.absolutePath
        }
        return ""
    }

    fun startVm(context: Context, config: VmConfig, qmpSocketPath: String): Int {
        return nativeStartVm(
            vmId = config.vmId,
            vmName = config.vmName,
            arch = config.arch.code,
            bootMode = config.bootMode.code,
            accelMode = config.accelMode.code,
            cpuCores = config.cpuCores,
            ramMb = config.ramMb,
            isoPath = config.isoPath,
            bootFromIso = config.bootFromIso,
            diskPath = config.diskPath,
            diskFormat = config.diskFormat.code,
            biosPath = config.biosFirmwarePath,
            qmpSocketPath = qmpSocketPath,
            vncDisplay = config.vncDisplay,
            qemuBinaryPath = resolvePackagedQemuBinary(context),
            enableNetwork = config.enableNetwork,
            enableAudio = config.enableAudio
        )
    }
}
