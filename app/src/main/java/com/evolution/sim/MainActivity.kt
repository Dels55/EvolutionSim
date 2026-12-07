package com.evolution.sim
import android.opengl.GLSurfaceView
import android.os.Bundle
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
                    }) { Text("Restore & Start") }
                }
            } else {
                AndroidView(factory = { ctx ->
                    GLSurfaceView(ctx).apply {
                        setEGLContextClientVersion(3)
                        setRenderer(object : GLSurfaceView.Renderer {
                            override fun onSurfaceCreated(gl: javax.microedition.khronos.opengles.GL10?, c: javax.microedition.khronos.egl.EGLConfig?) { NativeBridge.onSurfaceCreated() }
                            override fun onSurfaceChanged(gl: javax.microedition.khronos.opengles.GL10?, w: Int, h: Int) { NativeBridge.onSurfaceChanged(w,h) }
                            override fun onDrawFrame(gl: javax.microedition.khronos.opengles.GL10?) {
                                NativeBridge.stepSimulation(0.016f)
                                NativeBridge.drawFrame(true, 1f, 1500f, 1000f)
                            }
                        })
                    }
                }, Modifier.fillMaxSize())
            }
        }
    }
}
