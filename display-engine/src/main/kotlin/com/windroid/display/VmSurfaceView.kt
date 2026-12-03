package com.windroid.display

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Rect
import android.util.AttributeSet
import android.view.MotionEvent
import android.view.SurfaceHolder
import android.view.SurfaceView

class VmSurfaceView @JvmOverloads constructor(
    context: Context,
    attrs: AttributeSet? = null
) : SurfaceView(context, attrs), SurfaceHolder.Callback {

    private var rfbClient: VncRfbClient? = null
    private val paint = Paint(Paint.FILTER_BITMAP_FLAG)
    private val destRect = Rect()
    private val srcRect = Rect()
    private var lastHostWidth = 1024
    private var lastHostHeight = 768

    init {
        holder.addCallback(this)
    }

    fun attachClient(client: VncRfbClient) {
        rfbClient = client
    }

    fun renderFrame(bitmap: Bitmap) {
        val canvas: Canvas = holder.lockCanvas() ?: return
        try {
            lastHostWidth = bitmap.width
            lastHostHeight = bitmap.height
            srcRect.set(0, 0, bitmap.width, bitmap.height)
            destRect.set(0, 0, width, height)
            canvas.drawColor(Color.BLACK)
            canvas.drawBitmap(bitmap, srcRect, destRect, paint)
        } finally {
            holder.unlockCanvasAndPost(canvas)
        }
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        val client = rfbClient ?: return super.onTouchEvent(event)
        if (width <= 0 || height <= 0) return false

        val vmX = ((event.x / width) * client.fbWidth).toInt()
        val vmY = ((event.y / height) * client.fbHeight).toInt()

        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                client.sendPointerEvent(1, vmX, vmY) // Left button down
                return true
            }
            MotionEvent.ACTION_MOVE -> {
                client.sendPointerEvent(1, vmX, vmY)
                return true
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                client.sendPointerEvent(0, vmX, vmY) // Release
                return true
            }
        }
        return super.onTouchEvent(event)
    }

    override fun surfaceCreated(holder: SurfaceHolder) {}
    override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) {}
    override fun surfaceDestroyed(holder: SurfaceHolder) {}
}
