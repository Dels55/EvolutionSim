package com.evolution.sim

import android.opengl.GLSurfaceView
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import java.util.Locale
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10

class MainActivity : ComponentActivity() {
    private var isSimRunning by mutableStateOf(false)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            MaterialTheme(colorScheme = darkColorScheme()) {
                if (!isSimRunning) {
                    StartConfigScreen(onStartSimulation = { w, h, step, mode, prok, vir ->
                        NativeBridge.initSimulation(w, h, step, mode, prok, vir)
                        isSimRunning = true
                    })
                } else {
                    SimulationScreen(onBackToMenu = { isSimRunning = false })
                }
            }
        }
    }
}

@Composable
fun StartConfigScreen(
    onStartSimulation: (width: Float, height: Float, step: Float, mode: Int, prok: Boolean, vir: Boolean) -> Unit
) {
    var width by remember { mutableStateOf(2000f) }
    var height by remember { mutableStateOf(2000f) }
    var step by remember { mutableStateOf(20f) }
    var selectedMode by remember { mutableStateOf(0) }
    var enableProkaryotes by remember { mutableStateOf(true) }
    var enableViruses by remember { mutableStateOf(true) }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .background(Color(0xFF10121A))
            .padding(24.dp)
            .verticalScroll(rememberScrollState()),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        Text("Параметры нового мира", style = MaterialTheme.typography.headlineMedium, color = Color.White)

        Text("Размер карты: ${width.toInt()} x ${height.toInt()}", color = Color.LightGray)
        Slider(value = width, onValueChange = { width = it; height = it }, valueRange = 500f..5000f, steps = 8)

        Text("Цена деления сетки веществ: ${step.toInt()} ед.", color = Color.LightGray)
        Slider(value = step, onValueChange = { step = it }, valueRange = 5f..50f)

        Text("Режим мира:", color = Color.LightGray)
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(
                onClick = { selectedMode = 0 },
                colors = ButtonDefaults.buttonColors(
                    containerColor = if (selectedMode == 0) MaterialTheme.colorScheme.primary else Color.DarkGray
                )
            ) { Text("Чашка Петри") }

            Button(
                onClick = { selectedMode = 1 },
                colors = ButtonDefaults.buttonColors(
                    containerColor = if (selectedMode == 1) MaterialTheme.colorScheme.primary else Color.DarkGray
                )
            ) { Text("Террариум") }
        }

        Row(verticalAlignment = Alignment.CenterVertically) {
            Checkbox(checked = enableProkaryotes, onCheckedChange = { enableProkaryotes = it })
            Text("Включить Прокариотов", color = Color.White)
        }

        Row(verticalAlignment = Alignment.CenterVertically) {
            Checkbox(checked = enableViruses, onCheckedChange = { enableViruses = it })
            Text("Включить Вирусы / Фаги", color = Color.White)
        }

        Spacer(modifier = Modifier.height(12.dp))

        Button(
            onClick = { onStartSimulation(width, height, step, selectedMode, enableProkaryotes, enableViruses) },
            modifier = Modifier.fillMaxWidth().height(56.dp)
        ) {
            Text("Создать и запустить мир")
        }
    }
}

@Composable
fun SimulationScreen(onBackToMenu: () -> Unit) {
    var isVisualMode by remember { mutableStateOf(true) }
    var targetTPS by remember { mutableStateOf(60f) }
    var timeScale by remember { mutableStateOf(1.0f) }
    var isLinkedTimeTPS by remember { mutableStateOf(true) }

    Box(modifier = Modifier.fillMaxSize()) {
        AndroidView(
            factory = { context ->
                GLSurfaceView(context).apply {
                    setEGLContextClientVersion(3)
                    setRenderer(object : GLSurfaceView.Renderer {
                        override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
                            NativeBridge.onSurfaceCreated()
                        }
                        override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
                            NativeBridge.onSurfaceChanged(width, height)
                        }
                        override fun onDrawFrame(gl: GL10?) {
                            val dt = (1.0f / targetTPS) * timeScale
                            NativeBridge.stepSimulation(dt)
                            NativeBridge.drawFrame(isVisualMode, 1.0f, 0f, 0f)
                        }
                    })
                    renderMode = GLSurfaceView.RENDERMODE_CONTINUOUSLY
                }
            },
            modifier = Modifier.fillMaxSize()
        )

        Column(
            modifier = Modifier
                .align(Alignment.TopEnd)
                .background(Color(0xAA000000))
                .padding(12.dp)
                .width(220.dp),
            verticalArrangement = Arrangement.spacedBy(6.dp)
        ) {
            Button(onClick = { isVisualMode = !isVisualMode }, modifier = Modifier.fillMaxWidth()) {
                Text(if (isVisualMode) "Режим: Визуальный" else "Режим: Технический")
            }

            Text("TPS: ${targetTPS.toInt()}", color = Color.White)
            Slider(value = targetTPS, onValueChange = {
                targetTPS = it
                if (isLinkedTimeTPS) timeScale = targetTPS / 60.0f
            }, valueRange = 10f..240f)

            Text("Time Scale: ${String.format(Locale.US, "%.2f", timeScale)}x", color = Color.White)
            Slider(value = timeScale, onValueChange = { timeScale = it }, valueRange = 0.1f..10.0f)

            Row(verticalAlignment = Alignment.CenterVertically) {
                Checkbox(checked = isLinkedTimeTPS, onCheckedChange = { isLinkedTimeTPS = it })
                Text("Связать Time/TPS", color = Color.White)
            }

            Button(onClick = onBackToMenu, modifier = Modifier.fillMaxWidth()) {
                Text("В меню")
            }
        }
    }
}
