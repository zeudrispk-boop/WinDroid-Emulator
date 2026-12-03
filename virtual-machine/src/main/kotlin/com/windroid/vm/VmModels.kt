package com.windroid.vm

enum class ArchType(val code: Int) {
    X86_64(0),
    AARCH64(1)
}

enum class BootMode(val code: Int) {
    BIOS(0),
    UEFI(1)
}

enum class AccelMode(val code: Int) {
    AUTO(0),
    KVM(1),
    TCG(2)
}

enum class DiskFormat(val code: Int, val ext: String) {
    QCOW2(0, "qcow2"),
    RAW_IMG(1, "img"),
    VHD(2, "vhd")
}

enum class VmState(val code: Int) {
    STOPPED(0),
    STARTING(1),
    RUNNING(2),
    PAUSED(3),
    STOPPING(4),
    ERROR(5);

    companion object {
        fun fromCode(code: Int): VmState = entries.firstOrNull { it.code == code } ?: ERROR
    }
}

data class HostCapabilities(
    val hostArch: String,
    val cpuCores: Int,
    val totalRamMb: Long,
    val availableRamMb: Long,
    val recommendedMaxVmRamMb: Long,
    val kvmAvailable: Boolean,
    val kvmAccessible: Boolean,
    val kvmDiagnostic: String
)

data class VmConfig(
    val vmId: String,
    val vmName: String,
    val arch: ArchType = ArchType.X86_64,
    val bootMode: BootMode = BootMode.BIOS,
    val accelMode: AccelMode = AccelMode.AUTO,
    val cpuCores: Int = 2,
    val ramMb: Int = 1024,
    val displayWidth: Int = 1024,
    val displayHeight: Int = 768,
    val isoPath: String = "",
    val bootFromIso: Boolean = true,
    val diskPath: String = "",
    val diskFormat: DiskFormat = DiskFormat.QCOW2,
    val biosFirmwarePath: String = "",
    val vncDisplay: Int = 1,
    val enableNetwork: Boolean = true,
    val enableAudio: Boolean = false
)
