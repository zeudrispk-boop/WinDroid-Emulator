package com.windroid.vm

import android.content.Context
import org.json.JSONArray
import org.json.JSONObject
import java.io.File

class VmConfigRepository(private val context: Context) {

    private val configFile: File
        get() = File(context.filesDir, "vms.json")

    fun loadAll(): List<VmConfig> {
        if (!configFile.exists()) return emptyList()
        val raw = configFile.readText()
        if (raw.isBlank()) return emptyList()

        val arr = JSONArray(raw)
        val list = mutableListOf<VmConfig>()
        for (i in 0 until arr.length()) {
            val o = arr.getJSONObject(i)
            list.add(
                VmConfig(
                    vmId = o.getString("vmId"),
                    vmName = o.getString("vmName"),
                    arch = ArchType.entries.first { it.code == o.optInt("arch", 0) },
                    bootMode = BootMode.entries.first { it.code == o.optInt("bootMode", 0) },
                    accelMode = AccelMode.entries.first { it.code == o.optInt("accelMode", 0) },
                    cpuCores = o.optInt("cpuCores", 2),
                    ramMb = o.optInt("ramMb", 1024),
                    displayWidth = o.optInt("displayWidth", 1024),
                    displayHeight = o.optInt("displayHeight", 768),
                    isoPath = o.optString("isoPath", ""),
                    bootFromIso = o.optBoolean("bootFromIso", true),
                    diskPath = o.optString("diskPath", ""),
                    diskFormat = DiskFormat.entries.first { it.code == o.optInt("diskFormat", 0) },
                    biosFirmwarePath = o.optString("biosFirmwarePath", ""),
                    vncDisplay = o.optInt("vncDisplay", 1),
                    enableNetwork = o.optBoolean("enableNetwork", true),
                    enableAudio = o.optBoolean("enableAudio", false)
                )
            )
        }
        return list
    }

    fun save(config: VmConfig) {
        val all = loadAll().toMutableList()
        val idx = all.indexOfFirst { it.vmId == config.vmId }
        if (idx >= 0) {
            all[idx] = config
        } else {
            all.add(config)
        }
        persist(all)
    }

    fun delete(vmId: String) {
        val filtered = loadAll().filterNot { it.vmId == vmId }
        persist(filtered)
    }

    private fun persist(configs: List<VmConfig>) {
        val arr = JSONArray()
        for (c in configs) {
            val o = JSONObject().apply {
                put("vmId", c.vmId)
                put("vmName", c.vmName)
                put("arch", c.arch.code)
                put("bootMode", c.bootMode.code)
                put("accelMode", c.accelMode.code)
                put("cpuCores", c.cpuCores)
                put("ramMb", c.ramMb)
                put("displayWidth", c.displayWidth)
                put("displayHeight", c.displayHeight)
                put("isoPath", c.isoPath)
                put("bootFromIso", c.bootFromIso)
                put("diskPath", c.diskPath)
                put("diskFormat", c.diskFormat.code)
                put("biosFirmwarePath", c.biosFirmwarePath)
                put("vncDisplay", c.vncDisplay)
                put("enableNetwork", c.enableNetwork)
                put("enableAudio", c.enableAudio)
            }
            arr.put(o)
        }
        configFile.writeText(arr.toString(2))
    }
}
