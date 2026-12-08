package com.evolution.sim
import android.opengl.GLSurfaceView
import android.os.Bundle
import android.view.ScaleGestureDetector
import android.view.MotionEvent
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.*
import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.viewinterop.AndroidView

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            var active by remember { mutableStateOf(false) }
            if (!active) {
                Box(Modifier.fillMaxSize().background(Color.Black), Alignment.Center) {
                    Button({
                        NativeBridge.initSimulation(3000f, 2000f, 25f, 64, 0, true, true)
                        active = true
                    }) { Text("Запустить симуляцию (Stage 4)") }
                }
            } else {
                SimUI { active = false }
            }
        }
    }
}

@Composable
fun SimUI(onExit: () -> Unit) {
    val zoom = remember { mutableStateOf(1f) }
    val camX = remember { mutableStateOf(1500f) }
    val camY = remember { mutableStateOf(1000f) }

    Box(Modifier.fillMaxSize()) {
        AndroidView(factory = { ctx ->
            val scaleDetector = ScaleGestureDetector(ctx, object : ScaleGestureDetector.SimpleOnScaleGestureListener() {
                override fun onScale(d: ScaleGestureDetector): Boolean {
                    zoom.value = (zoom.value * d.scaleFactor).coerceIn(0.2f, 5f)
                    return true
                }
            })
            GLSurfaceView(ctx).apply {
                setEGLContextClientVersion(3)
                setRenderer(object : GLSurfaceView.Renderer {
                    override fun onSurfaceCreated(gl: javax.microedition.khronos.opengles.GL10?, c: javax.microedition.khronos.egl.EGLConfig?) { NativeBridge.onSurfaceCreated() }
                    override fun onSurfaceChanged(gl: javax.microedition.khronos.opengles.GL10?, w: Int, h: Int) { NativeBridge.onSurfaceChanged(w,h) }
                    override fun onDrawFrame(gl: javax.microedition.khronos.opengles.GL10?) {
                        NativeBridge.stepSimulation(0.016f)
                        NativeBridge.drawFrame(true, zoom.value, camX.value, camY.value)
                    }
                })
                setOnTouchListener { _, event ->
                    scaleDetector.onTouchEvent(event)
                    true
                }
            }
        }, Modifier.fillMaxSize())
        
        Button(onExit, Modifier.align(Alignment.TopEnd).padding(16.dp)) { Text("В меню") }
    }
}
