package com.windroid.display

import android.graphics.Bitmap
import java.io.BufferedInputStream
import java.io.DataInputStream
import java.io.DataOutputStream
import java.net.InetSocketAddress
import java.net.Socket
import java.util.concurrent.atomic.AtomicBoolean

class VncRfbClient(
    private val host: String = "127.0.0.1",
    private val port: Int = 5901,
    private val onFrameUpdate: (Bitmap) -> Unit,
    private val onDisconnected: (String) -> Unit
) {
    private val running = AtomicBoolean(false)
    private var socket: Socket? = null
    private var out: DataOutputStream? = null
    private var worker: Thread? = null

    @Volatile
    var fbWidth: Int = 1024
        private set

    @Volatile
    var fbHeight: Int = 768
        private set

    fun start() {
        if (running.getAndSet(true)) return
        worker = Thread({
            try {
                runLoop()
            } catch (e: Exception) {
                if (running.get()) {
                    onDisconnected(e.message ?: "RFB connection closed")
                }
            } finally {
                stop()
            }
        }, "WinDroid-RFB").apply { start() }
    }

    fun stop() {
        running.set(false)
        try {
            socket?.close()
        } catch (_: Exception) {
        }
        socket = null
        out = null
    }

    private fun runLoop() {
        val sock = Socket()
        sock.connect(InetSocketAddress(host, port), 5000)
        sock.tcpNoDelay = true
        socket = sock

        val input = DataInputStream(BufferedInputStream(sock.getInputStream(), 65536))
        val output = DataOutputStream(sock.getOutputStream())
        out = output

        // 1. ProtocolVersion handshake (RFB 003.008)
        val verBytes = ByteArray(12)
        input.readFully(verBytes)
        output.write("RFB 003.008\n".toByteArray(Charsets.US_ASCII))
        output.flush()

        // 2. Security types
        val numSecTypes = input.readUnsignedByte()
        if (numSecTypes == 0) {
            throw IllegalStateException("VNC server rejected connection")
        }
        val secTypes = ByteArray(numSecTypes)
        input.readFully(secTypes)
        // Choose Security Type 1 (None - loopback only)
        output.writeByte(1)
        output.flush()

        val secResult = input.readInt()
        if (secResult != 0) {
            throw IllegalStateException("VNC security handshake failed: $secResult")
        }

        // 3. ClientInit (shared = 1)
        output.writeByte(1)
        output.flush()

        // 4. ServerInit
        fbWidth = input.readUnsignedShort()
        fbHeight = input.readUnsignedShort()
        val pixelFormat = ByteArray(16)
        input.readFully(pixelFormat)
        val nameLen = input.readInt()
        if (nameLen > 0 && nameLen < 4096) {
            val nameBytes = ByteArray(nameLen)
            input.readFully(nameBytes)
        }

        // 5. SetPixelFormat to 32-bit RGBX (little endian: B, G, R, X)
        synchronized(output) {
            output.writeByte(0) // SetPixelFormat
            output.write(ByteArray(3))
            output.writeByte(32) // bpp
            output.writeByte(24) // depth
            output.writeByte(0)  // big-endian = 0
            output.writeByte(1)  // true-color = 1
            output.writeShort(255) // red-max
            output.writeShort(255) // green-max
            output.writeShort(255) // blue-max
            output.writeByte(16) // red-shift
            output.writeByte(8)  // green-shift
            output.writeByte(0)  // blue-shift
            output.write(ByteArray(3))

            // 6. SetEncodings (Raw = 0)
            output.writeByte(2)
            output.writeByte(0)
            output.writeShort(1)
            output.writeInt(0)
            output.flush()
        }

        val pixels = IntArray(fbWidth * fbHeight)
        val bitmap = Bitmap.createBitmap(fbWidth, fbHeight, Bitmap.Config.ARGB_8888)

        requestUpdate(output, incremental = false, w = fbWidth, h = fbHeight)

        while (running.get()) {
            val msgType = input.readUnsignedByte()
            when (msgType) {
                0 -> { // FramebufferUpdate
                    input.readUnsignedByte() // padding
                    val numRects = input.readUnsignedShort()
                    for (r in 0 until numRects) {
                        val rx = input.readUnsignedShort()
                        val ry = input.readUnsignedShort()
                        val rw = input.readUnsignedShort()
                        val rh = input.readUnsignedShort()
                        val enc = input.readInt()
                        if (enc == 0) { // Raw
                            val rowBytes = ByteArray(rw * 4)
                            for (row in 0 until rh) {
                                input.readFully(rowBytes)
                                val py = ry + row
                                if (py >= fbHeight) continue
                                val baseIdx = py * fbWidth
                                for (col in 0 until rw) {
                                    val px = rx + col
                                    if (px >= fbWidth) continue
                                    val bi = col * 4
                                    val b = rowBytes[bi].toInt() and 0xFF
                                    val g = rowBytes[bi + 1].toInt() and 0xFF
                                    val red = rowBytes[bi + 2].toInt() and 0xFF
                                    pixels[baseIdx + px] = (0xFF shl 24) or (red shl 16) or (g shl 8) or b
                                }
                            }
                        }
                    }
                    bitmap.setPixels(pixels, 0, fbWidth, 0, 0, fbWidth, fbHeight)
                    onFrameUpdate(bitmap)
                    requestUpdate(output, incremental = true, w = fbWidth, h = fbHeight)
                }
                1 -> { // SetColourMapEntries
                    input.readUnsignedByte()
                    input.readUnsignedShort()
                    val count = input.readUnsignedShort()
                    input.skipBytes(count * 6)
                }
                2 -> { /* Bell */ }
                3 -> { // ServerCutText
                    input.skipBytes(3)
                    val len = input.readInt()
                    if (len > 0) input.skipBytes(len)
                }
            }
        }
    }

    private fun requestUpdate(output: DataOutputStream, incremental: Boolean, w: Int, h: Int) {
        synchronized(output) {
            output.writeByte(3) // FramebufferUpdateRequest
            output.writeByte(if (incremental) 1 else 0)
            output.writeShort(0)
            output.writeShort(0)
            output.writeShort(w)
            output.writeShort(h)
            output.flush()
        }
    }

    fun sendPointerEvent(buttonMask: Int, x: Int, y: Int) {
        val output = out ?: return
        val clampedX = x.coerceIn(0, (fbWidth - 1).coerceAtLeast(0))
        val clampedY = y.coerceIn(0, (fbHeight - 1).coerceAtLeast(0))
        Thread {
            try {
                synchronized(output) {
                    output.writeByte(5) // PointerEvent
                    output.writeByte(buttonMask)
                    output.writeShort(clampedX)
                    output.writeShort(clampedY)
                    output.flush()
                }
            } catch (_: Exception) {
            }
        }.start()
    }

    fun sendKeyEvent(down: Boolean, keysym: Int) {
        val output = out ?: return
        Thread {
            try {
                synchronized(output) {
                    output.writeByte(4) // KeyEvent
                    output.writeByte(if (down) 1 else 0)
                    output.writeShort(0)
                    output.writeInt(keysym)
                    output.flush()
                }
            } catch (_: Exception) {
            }
        }.start()
    }
}
