package com.evolution.sim
import android.opengl.GLSurfaceView
import android.os.Bundle
import android.view.*
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.*
import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.*
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.unit.*
import androidx.compose.ui.viewinterop.AndroidView

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            var active by remember { mutableStateOf(false) }
            if (!active) {
                Box(Modifier.fillMaxSize().background(Color.Black), Alignment.Center) {
                    Button({
                        NativeBridge.initSimulation(3000f, 2000f, 25f, 64, 3, 3, 0, true, true, 1f, 0.3f, 270f)
                        active = true
                    }) { Text("Запустить Stage 4") }
                }
            } else {
                SimView { active = false }
            }
        }
    }
}

@Composable
fun SimView(onExit: () -> Unit) {
    val zoom = remember { mutableStateOf(1f) }
    var qP by remember { mutableStateOf(2f) }
    var qB by remember { mutableStateOf(2f) }
    Box(Modifier.fillMaxSize()) {
        AndroidView(factory = { ctx ->
            GLSurfaceView(ctx).apply {
                setEGLContextClientVersion(3)
                setRenderer(object : GLSurfaceView.Renderer {
                    override fun onSurfaceCreated(gl: javax.microedition.khronos.opengles.GL10?, c: javax.microedition.khronos.egl.EGLConfig?) { NativeBridge.onSurfaceCreated() }
                    override fun onSurfaceChanged(gl: javax.microedition.khronos.opengles.GL10?, w: Int, h: Int) { NativeBridge.onSurfaceChanged(w,h) }
                    override fun onDrawFrame(gl: javax.microedition.khronos.opengles.GL10?) {
                        NativeBridge.stepSimulation(0.016f)
                        NativeBridge.drawFrame(true, zoom.value, 1500f, 1000f, qP.toInt(), qB.toInt())
                    }
                })
            }
        }, Modifier.fillMaxSize())
        Column(Modifier.align(Alignment.TopEnd).width(200.dp).background(Color(0x99000000)).padding(8.dp)) {
            Text("Zoom: ${String.format("%.1f", zoom.value)}", Color.White)
            Slider(zoom.value, {zoom.value=it}, valueRange=0.2f..5f)
            Button(onExit, Modifier.fillMaxWidth()) { Text("Меню") }
        }
    }
}
