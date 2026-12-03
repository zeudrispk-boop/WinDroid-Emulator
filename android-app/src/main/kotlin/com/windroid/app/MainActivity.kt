package com.windroid.app

import android.content.Intent
import android.net.Uri
import android.os.Bundle
import android.widget.ArrayAdapter
import android.widget.Button
import android.widget.CheckBox
import android.widget.EditText
import android.widget.Spinner
import android.widget.TextView
import android.widget.Toast
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AppCompatActivity
import com.windroid.engine.NativeEngineBridge
import com.windroid.storage.SafStorageManager
import com.windroid.vm.BootMode
import com.windroid.vm.DiskFormat
import com.windroid.vm.VmConfig
import com.windroid.vm.VmConfigRepository
import java.io.File
import java.util.UUID

class MainActivity : AppCompatActivity() {

    private lateinit var repo: VmConfigRepository
    private lateinit var storage: SafStorageManager

    private lateinit var tvHostInfo: TextView
    private lateinit var tvIsoSelected: TextView
    private lateinit var etVmName: EditText
    private lateinit var etRamMb: EditText
    private lateinit var etCores: EditText
    private lateinit var etDiskGb: EditText
    private lateinit var spinnerBootMode: Spinner
    private lateinit var spinnerDiskFormat: Spinner
    private lateinit var cbBootFromIso: CheckBox

    private var selectedIsoPath: String = ""

    private val pickIsoLauncher =
        registerForActivityResult(ActivityResultContracts.OpenDocument()) { uri: Uri? ->
            if (uri == null) return@registerForActivityResult
            storage.persistUriPermission(uri)
            tvIsoSelected.text = "Importing ISO..."
            Thread {
                try {
                    val file = storage.importToAppStorage(uri, "isos")
                    selectedIsoPath = file.absolutePath
                    runOnUiThread {
                        tvIsoSelected.text = "ISO: ${file.name} (${file.length() / (1024 * 1024)} MB)"
                    }
                } catch (e: Exception) {
                    runOnUiThread {
                        tvIsoSelected.text = "ISO import failed: ${e.message}"
                    }
                }
            }.start()
        }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)

        repo = VmConfigRepository(this)
        storage = SafStorageManager(this)

        tvHostInfo = findViewById(R.id.tvHostInfo)
        tvIsoSelected = findViewById(R.id.tvIsoSelected)
        etVmName = findViewById(R.id.etVmName)
        etRamMb = findViewById(R.id.etRamMb)
        etCores = findViewById(R.id.etCores)
        etDiskGb = findViewById(R.id.etDiskGb)
        spinnerBootMode = findViewById(R.id.spinnerBootMode)
        spinnerDiskFormat = findViewById(R.id.spinnerDiskFormat)
        cbBootFromIso = findViewById(R.id.cbBootFromIso)

        spinnerBootMode.adapter = ArrayAdapter(
            this,
            android.R.layout.simple_spinner_dropdown_item,
            listOf("BIOS (Legacy / Win7 / Tiny10)", "UEFI (GPT / Win10-11)")
        )
        spinnerDiskFormat.adapter = ArrayAdapter(
            this,
            android.R.layout.simple_spinner_dropdown_item,
            listOf("QCOW2 (Dynamic)", "RAW (.img)", "VHD (.vhd)")
        )

        val host = NativeEngineBridge.detectHost()
        tvHostInfo.text = buildString {
            appendLine("Arch: ${host.hostArch} | Cores: ${host.cpuCores}")
            appendLine("RAM: ${host.availableRamMb} MB free / ${host.totalRamMb} MB total")
            appendLine("Safe Max VM RAM: ${host.recommendedMaxVmRamMb} MB")
            append("Accel: ${if (host.kvmAccessible) "KVM" else "TCG (Software)"}")
        }
        etRamMb.setText(host.recommendedMaxVmRamMb.toString())
        etCores.setText(if (host.cpuCores >= 4) "2" else "1")

        findViewById<Button>(R.id.btnPickIso).setOnClickListener {
            pickIsoLauncher.launch(arrayOf("*/*"))
        }

        findViewById<Button>(R.id.btnLaunchVm).setOnClickListener {
            createAndLaunchVm()
        }
    }

    private fun createAndLaunchVm() {
        val vmName = etVmName.text.toString().ifBlank { "Windows-VM" }
        val ramMb = etRamMb.text.toString().toIntOrNull() ?: 1024
        val cores = etCores.text.toString().toIntOrNull() ?: 2
        val diskGb = etDiskGb.text.toString().toLongOrNull() ?: 12L
        val bootMode = if (spinnerBootMode.selectedItemPosition == 1) BootMode.UEFI else BootMode.BIOS
        val diskFmt = when (spinnerDiskFormat.selectedItemPosition) {
            1 -> DiskFormat.RAW_IMG
            2 -> DiskFormat.VHD
            else -> DiskFormat.QCOW2
        }

        val vmId = UUID.randomUUID().toString().take(8)
        val diskFile = File(storage.getVmDiskDirectory(vmId), "disk0.${diskFmt.ext}")

        val qemuImgBin = NativeEngineBridge.resolvePackagedQemuImg(this)
        val rc = NativeEngineBridge.nativeCreateDisk(
            qemuImgBin,
            diskFile.absolutePath,
            diskGb,
            diskFmt.code
        )
        if (rc != 0) {
            Toast.makeText(
                this,
                "Failed to create virtual disk (code $rc). Ensure QEMU binaries are packaged.",
                Toast.LENGTH_LONG
            ).show()
            return
        }

        val cfg = VmConfig(
            vmId = vmId,
            vmName = vmName,
            bootMode = bootMode,
            cpuCores = cores,
            ramMb = ramMb,
            isoPath = selectedIsoPath,
            bootFromIso = cbBootFromIso.isChecked,
            diskPath = diskFile.absolutePath,
            diskFormat = diskFmt
        )
        repo.save(cfg)

        val intent = Intent(this, VmDisplayActivity::class.java).apply {
            putExtra(VmDisplayActivity.EXTRA_VM_ID, vmId)
        }
        startActivity(intent)
    }
}
