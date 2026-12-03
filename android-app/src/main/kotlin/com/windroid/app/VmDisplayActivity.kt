package com.windroid.app

import android.os.Bundle
import android.view.KeyEvent
import android.view.View
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.inputmethod.InputMethodManager
import android.widget.Button
import android.widget.TextView
import androidx.appcompat.app.AppCompatActivity
import com.windroid.display.VmSurfaceView
import com.windroid.display.VncRfbClient
import com.windroid.engine.EngineCallback
import com.windroid.engine.NativeEngineBridge
import com.windroid.input.VirtualInputController
import com.windroid.storage.SafStorageManager
import com.windroid.vm.VmConfigRepository
import com.windroid.vm.VmState

class VmDisplayActivity : AppCompatActivity(), EngineCallback {

    companion object {
        const val EXTRA_VM_ID = "extra_vm_id"
    }

    private lateinit var surfaceView: VmSurfaceView
    private lateinit var tvStatus: TextView
    private lateinit var inputController: VirtualInputController

    private var rfbClient: VncRfbClient? = null
    private var isPaused = false
    private var isFullscreen = false

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_vm_display)

        surfaceView = findViewById(R.id.vmSurfaceView)
        tvStatus = findViewById(R.id.tvVmStatus)
        inputController = VirtualInputController { rfbClient }

        val vmId = intent.getStringExtra(EXTRA_VM_ID) ?: return finish()
        val cfg = VmConfigRepository(this).loadAll().firstOrNull { it.vmId == vmId }
            ?: return finish()

        NativeEngineBridge.nativeSetCallback(this)

        val qmpSocket = SafStorageManager(this).getQmpSocketPath(vmId)
        val rc = NativeEngineBridge.startVm(this, cfg, qmpSocket)
        if (rc != 0) {
            tvStatus.text = "Failed to start QEMU (code $rc)"
        } else {
            connectVncWithRetry(5900 + cfg.vncDisplay)
        }

        findViewById<Button>(R.id.btnPauseResume).setOnClickListener { btn ->
            if (!isPaused) {
                if (NativeEngineBridge.nativePauseVm() == 0) {
                    isPaused = true
                    (btn as Button).text = "Resume"
                }
            } else {
                if (NativeEngineBridge.nativeResumeVm() == 0) {
                    isPaused = false
                    (btn as Button).text = "Pause"
                }
            }
        }

        findViewById<Button>(R.id.btnReset).setOnClickListener {
            NativeEngineBridge.nativeResetVm()
        }

        findViewById<Button>(R.id.btnShutdown).setOnClickListener {
            NativeEngineBridge.nativePowerdownVm()
        }

        findViewById<Button>(R.id.btnKeyboard).setOnClickListener {
            val imm = getSystemService(INPUT_METHOD_SERVICE) as InputMethodManager
            surfaceView.requestFocus()
            imm.showSoftInput(surfaceView, InputMethodManager.SHOW_FORCED)
        }

        findViewById<Button>(R.id.btnCtrlAltDel).setOnClickListener {
            NativeEngineBridge.nativeSendCtrlAltDel()
        }

        findViewById<Button>(R.id.btnFullscreen).setOnClickListener {
            toggleFullscreen()
        }
    }

    private fun connectVncWithRetry(port: Int) {
        Thread {
            Thread.sleep(800)
            val client = VncRfbClient(
                host = "127.0.0.1",
                port = port,
                onFrameUpdate = { bmp -> surfaceView.renderFrame(bmp) },
                onDisconnected = { reason ->
                    runOnUiThread { tvStatus.text = "Display disconnected: $reason" }
                }
            )
            rfbClient = client
            surfaceView.attachClient(client)
            client.start()
        }.start()
    }

    private fun toggleFullscreen() {
        isFullscreen = !isFullscreen
        val controls = findViewById<View>(R.id.controlBar)
        controls.visibility = if (isFullscreen) View.GONE else View.VISIBLE

        if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.R) {
            val controller = window.insetsController ?: return
            if (isFullscreen) {
                controller.hide(WindowInsets.Type.systemBars())
                controller.systemBarsBehavior =
                    WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            } else {
                controller.show(WindowInsets.Type.systemBars())
            }
        }
    }

    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean {
        if (inputController.sendAndroidKeyEvent(event)) return true
        return super.onKeyDown(keyCode, event)
    }

    override fun onKeyUp(keyCode: Int, event: KeyEvent): Boolean {
        if (inputController.sendAndroidKeyEvent(event)) return true
        return super.onKeyUp(keyCode, event)
    }

    override fun onVmStateChanged(stateCode: Int, message: String) {
        val state = VmState.fromCode(stateCode)
        runOnUiThread {
            tvStatus.text = "${state.name}: $message"
        }
    }

    override fun onEngineLog(line: String) {
        // Available for log viewer / diagnostics
    }

    override fun onDestroy() {
        rfbClient?.stop()
        NativeEngineBridge.nativeForceStopVm()
        NativeEngineBridge.nativeSetCallback(null)
        super.onDestroy()
    }
}
