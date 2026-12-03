package com.windroid.storage

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.provider.OpenableColumns
import java.io.File
import java.io.FileOutputStream

class SafStorageManager(private val context: Context) {

    fun persistUriPermission(uri: Uri) {
        val flags = Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_WRITE_URI_PERMISSION
        try {
            context.contentResolver.takePersistableUriPermission(uri, flags)
        } catch (_: SecurityException) {
            try {
                context.contentResolver.takePersistableUriPermission(
                    uri,
                    Intent.FLAG_GRANT_READ_URI_PERMISSION
                )
            } catch (_: SecurityException) {
                // Non-persistable provider; caller will import into app storage
            }
        }
    }

    fun getDisplayName(uri: Uri): String {
        context.contentResolver.query(uri, null, null, null, null)?.use { cursor ->
            val idx = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME)
            if (idx >= 0 && cursor.moveToFirst()) {
                return cursor.getString(idx) ?: "image.bin"
            }
        }
        return uri.lastPathSegment?.substringAfterLast('/') ?: "image.bin"
    }

    /**
     * Copies a SAF-selected ISO or disk image into app-private VM storage
     * so native QEMU can open it directly without root or SELinux path issues.
     */
    fun importToAppStorage(uri: Uri, subDir: String, onProgress: (Long) -> Unit = {}): File {
        val dir = File(context.filesDir, subDir).apply { mkdirs() }
        val safeName = getDisplayName(uri).replace(Regex("[^A-Za-z0-9._-]"), "_")
        val destFile = File(dir, safeName)

        context.contentResolver.openInputStream(uri)?.use { input ->
            FileOutputStream(destFile).use { output ->
                val buffer = ByteArray(1024 * 1024) // 1 MB chunk
                var total = 0L
                while (true) {
                    val read = input.read(buffer)
                    if (read <= 0) break
                    output.write(buffer, 0, read)
                    total += read
                    onProgress(total)
                }
                output.flush()
            }
        } ?: throw IllegalStateException("Unable to open selected SAF URI: $uri")

        return destFile
    }

    fun getVmDiskDirectory(vmId: String): File =
        File(context.filesDir, "disks/$vmId").apply { mkdirs() }

    fun getQmpSocketPath(vmId: String): String {
        val dir = File(context.cacheDir, "qmp").apply { mkdirs() }
        return File(dir, "$vmId.sock").absolutePath
    }
}
