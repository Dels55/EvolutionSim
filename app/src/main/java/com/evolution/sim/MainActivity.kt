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
import kotlinx.coroutines.delay

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            var isSimRunning by remember { mutableStateOf(false) }
            MaterialTheme(colorScheme = darkColorScheme()) {
                if (!isSimRunning) {
                    StartScreen { isSimRunning = true }
                } else {
                    SimScreen { isSimRunning = false }
                }
            }
        }
    }
}

@Composable
fun SimScreen(onBack: () -> Unit) {
    val zoom = remember { mutableStateOf(1.0f) }
    val camX = remember { mutableStateOf(1500f) }
    val camY = remember { mutableStateOf(1000f) }
    var showSettings by remember { mutableStateOf(false) }
    
    // Графические настройки
    var qualityParticles by remember { mutableStateOf(1f) } // 0, 1, 2
    var qualityBloom by remember { mutableStateOf(2f) }    // 0, 1, 2
    var fpsLimit by remember { mutableStateOf(60f) }

    Box(Modifier.fillMaxSize()) {
        AndroidView(factory = { ctx ->
            GLSurfaceView(ctx).apply {
                setEGLContextClientVersion(3)
                setRenderer(object : GLSurfaceView.Renderer {
                    override fun onSurfaceCreated(gl: javax.microedition.khronos.opengles.GL10?, c: javax.microedition.khronos.egl.EGLConfig?) { NativeBridge.onSurfaceCreated() }
                    override fun onSurfaceChanged(gl: javax.microedition.khronos.opengles.GL10?, w: Int, h: Int) { NativeBridge.onSurfaceChanged(w,h) }
                    override fun onDrawFrame(gl: javax.microedition.khronos.opengles.GL10?) {
                        NativeBridge.stepSimulation(1f/fpsLimit)
                        NativeBridge.drawFrame(true, zoom.value, camX.value, camY.value)
                    }
                })
            }
        }, Modifier.fillMaxSize())

        // Панель настроек
        if (showSettings) {
            Column(Modifier.align(Alignment.Center).width(300.dp).background(Color(0xEE111111)).padding(16.dp)) {
                Text("Настройки графики", Color.White, fontSize = 20.sp)
                Text("Частицы: ${if(qualityParticles<1) "Откл" else if(qualityParticles<2) "Средне" else "Высоко"}")
                Slider(qualityParticles, {qualityParticles=it}, valueRange = 0f..2f, steps = 1)
                Text("Свечение: ${if(qualityBloom<1) "Откл" else if(qualityBloom<2) "Низкое" else "Высоко"}")
                Slider(qualityBloom, {qualityBloom=it}, valueRange = 0f..2f, steps = 1)
                Text("Лимит FPS: ${fpsLimit.toInt()}")
                Slider(fpsLimit, {fpsLimit=it}, valueRange = 30f..120f, steps = 2)
                Button({showSettings=false}, Modifier.fillMaxWidth()) { Text("Закрыть") }
            }
        }
        
        Button({showSettings=true}, Modifier.align(Alignment.TopEnd).padding(16.dp)) { Text("Графика") }
        Button(onBack, Modifier.align(Alignment.BottomStart).padding(16.dp)) { Text("В меню") }
    }
}

@Composable fun StartScreen(onStart: () -> Unit) { 
    Column(Modifier.fillMaxSize().background(Color.Black).padding(32.dp)) {
        Text("Evolution Sim: Stage 4", Color.White, fontSize = 24.sp)
        Spacer(Modifier.height(32.dp))
        Button(onStart, Modifier.fillMaxWidth().height(64.dp)) { Text("Запустить мир") }
    }
}
