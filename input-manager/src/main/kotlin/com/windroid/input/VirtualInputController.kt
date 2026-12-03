package com.windroid.input

import android.view.KeyEvent
import com.windroid.display.VncRfbClient

class VirtualInputController(private val rfbClientProvider: () -> VncRfbClient?) {

    fun sendAndroidKeyEvent(event: KeyEvent): Boolean {
        val client = rfbClientProvider() ?: return false
        val keysym = mapAndroidKeyToX11Keysym(event)
        if (keysym == 0) return false

        val isDown = event.action == KeyEvent.ACTION_DOWN
        client.sendKeyEvent(isDown, keysym)
        return true
    }

    fun tapKeysym(keysym: Int) {
        val client = rfbClientProvider() ?: return
        client.sendKeyEvent(true, keysym)
        client.sendKeyEvent(false, keysym)
    }

    fun sendRightClick(x: Int, y: Int) {
        val client = rfbClientProvider() ?: return
        client.sendPointerEvent(4, x, y)
        client.sendPointerEvent(0, x, y)
    }

    fun sendWindowsKey() {
        tapKeysym(0xFFEB) // Super_L
    }

    private fun mapAndroidKeyToX11Keysym(event: KeyEvent): Int {
        val unicode = event.unicodeChar
        if (unicode in 0x20..0x7E) {
            return unicode
        }
        return when (event.keyCode) {
            KeyEvent.KEYCODE_ENTER -> 0xFF0D
            KeyEvent.KEYCODE_DEL -> 0xFF08
            KeyEvent.KEYCODE_TAB -> 0xFF09
            KeyEvent.KEYCODE_ESCAPE -> 0xFF1B
            KeyEvent.KEYCODE_SPACE -> 0x0020
            KeyEvent.KEYCODE_DPAD_UP -> 0xFF52
            KeyEvent.KEYCODE_DPAD_DOWN -> 0xFF54
            KeyEvent.KEYCODE_DPAD_LEFT -> 0xFF51
            KeyEvent.KEYCODE_DPAD_RIGHT -> 0xFF53
            KeyEvent.KEYCODE_FORWARD_DEL -> 0xFFFF
            KeyEvent.KEYCODE_SHIFT_LEFT -> 0xFFE1
            KeyEvent.KEYCODE_SHIFT_RIGHT -> 0xFFE2
            KeyEvent.KEYCODE_CTRL_LEFT -> 0xFFE3
            KeyEvent.KEYCODE_ALT_LEFT -> 0xFFE9
            KeyEvent.KEYCODE_F1 -> 0xFFBE
            KeyEvent.KEYCODE_F2 -> 0xFFBF
            KeyEvent.KEYCODE_F8 -> 0xFFC5
            KeyEvent.KEYCODE_F10 -> 0xFFC7
            KeyEvent.KEYCODE_F12 -> 0xFFC9
            else -> 0
        }
    }
}
