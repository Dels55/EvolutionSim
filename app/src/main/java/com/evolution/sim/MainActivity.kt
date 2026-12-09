package com.evolution.sim

import android.opengl.GLSurfaceView
import android.os.Bundle
import android.view.MotionEvent
import android.view.ScaleGestureDetector
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.viewinterop.AndroidView
import kotlinx.coroutines.delay
import java.util.Locale
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10

class MainActivity : ComponentActivity() {
    private var isSimRunning by mutableStateOf(false)
    private var worldW by mutableStateOf(3000f)
    private var worldH by mutableStateOf(2000f)
    private var initLightInt by mutableStateOf(1.0f)
    private var initLightDiff by mutableStateOf(0.35f)
    private var initLightAng by mutableStateOf(270f)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            MaterialTheme(colorScheme = darkColorScheme()) {
                if (!isSimRunning) {
                    StartConfigScreen(onStartSimulation = { w, h, step, maxCells, pher, prot, mode, prok, vir, lInt, lDiff, lAng ->
                        worldW = w
                        worldH = h
                        initLightInt = lInt
                        initLightDiff = lDiff
                        initLightAng = lAng
                        NativeBridge.initSimulation(w, h, step, maxCells, pher, prot, mode, prok, vir, lInt, lDiff, lAng)
                        isSimRunning = true
                    })
                } else {
                    SimulationScreen(
                        initialCamX = worldW * 0.5f,
                        initialCamY = worldH * 0.5f,
                        initialLightInt = initLightInt,
                        initialLightDiff = initLightDiff,
                        initialLightAng = initLightAng,
                        onBackToMenu = { isSimRunning = false }
                    )
                }
            }
        }
    }
}

@Composable
fun StartConfigScreen(
    onStartSimulation: (
        width: Float, height: Float, step: Float, maxCells: Int,
        pher: Int, prot: Int, mode: Int, prok: Boolean, vir: Boolean,
        lInt: Float, lDiff: Float, lAng: Float
    ) -> Unit
) {
    var width by remember { mutableStateOf(3000f) }
    var height by remember { mutableStateOf(2000f) }
    var step by remember { mutableStateOf(25f) }
    var maxCellsPerOrg by remember { mutableStateOf(64f) }
    var numPheromones by remember { mutableStateOf(3f) }
    var numProteins by remember { mutableStateOf(3f) }
    var selectedMode by remember { mutableStateOf(0) }
    var enableProkaryotes by remember { mutableStateOf(true) }
    var enableViruses by remember { mutableStateOf(true) }
    var lightIntensity by remember { mutableStateOf(1.0f) }
    var lightDiffusion by remember { mutableStateOf(0.35f) }
    var lightAngle by remember { mutableStateOf(270f) }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .background(Color(0xFF10121A))
            .padding(20.dp)
            .verticalScroll(rememberScrollState()),
        verticalArrangement = Arrangement.spacedBy(10.dp)
    ) {
        Text("Параметры мира и симуляции", style = MaterialTheme.typography.headlineMedium, color = Color.White)

        Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Column(modifier = Modifier.weight(1f)) {
                Text("Ширина карты: ${width.toInt()}", color = Color.LightGray)
                Slider(value = width, onValueChange = { width = it }, valueRange = 1000f..6000f)
            }
            Column(modifier = Modifier.weight(1f)) {
                Text("Высота карты: ${height.toInt()}", color = Color.LightGray)
                Slider(value = height, onValueChange = { height = it }, valueRange = 1000f..6000f)
            }
        }

        Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Column(modifier = Modifier.weight(1f)) {
                Text("Цена деления сетки: ${step.toInt()}", color = Color.LightGray)
                Slider(value = step, onValueChange = { step = it }, valueRange = 10f..60f)
            }
            Column(modifier = Modifier.weight(1f)) {
                Text("Макс. клеток в организме: ${maxCellsPerOrg.toInt()}", color = Color.LightGray)
                Slider(value = maxCellsPerOrg, onValueChange = { maxCellsPerOrg = it }, valueRange = 1f..256f)
            }
        }

        Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Column(modifier = Modifier.weight(1f)) {
                Text("Феромоны: ${numPheromones.toInt()}", color = Color.LightGray)
                Slider(value = numPheromones, onValueChange = { numPheromones = it }, valueRange = 3f..30f, steps = 26)
            }
            Column(modifier = Modifier.weight(1f)) {
                Text("Белки: ${numProteins.toInt()}", color = Color.LightGray)
                Slider(value = numProteins, onValueChange = { numProteins = it }, valueRange = 3f..30f, steps = 26)
            }
        }

        Text("Глобальное освещение:", color = Color.LightGray)
        Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            Column(modifier = Modifier.weight(1f)) {
                Text("Сила: ${String.format(Locale.US, "%.2f", lightIntensity)}", color = Color.Gray)
                Slider(value = lightIntensity, onValueChange = { lightIntensity = it }, valueRange = 0.0f..2.0f)
            }
            Column(modifier = Modifier.weight(1f)) {
                Text("Диффузия: ${String.format(Locale.US, "%.2f", lightDiffusion)}", color = Color.Gray)
                Slider(value = lightDiffusion, onValueChange = { lightDiffusion = it }, valueRange = 0.0f..1.0f)
            }
            Column(modifier = Modifier.weight(1f)) {
                Text("Угол: ${lightAngle.toInt()}°", color = Color.Gray)
                Slider(value = lightAngle, onValueChange = { lightAngle = it }, valueRange = 0f..360f)
            }
        }

        Row(horizontalArrangement = Arrangement.spacedBy(12.dp), verticalAlignment = Alignment.CenterVertically) {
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

            Row(verticalAlignment = Alignment.CenterVertically) {
                Checkbox(checked = enableProkaryotes, onCheckedChange = { enableProkaryotes = it })
                Text("Прокариоты", color = Color.White)
            }

            Row(verticalAlignment = Alignment.CenterVertically) {
                Checkbox(checked = enableViruses, onCheckedChange = { enableViruses = it })
                Text("Вирусы", color = Color.White)
            }
        }

        Spacer(modifier = Modifier.height(6.dp))

        Button(
            onClick = {
                onStartSimulation(
                    width, height, step, maxCellsPerOrg.toInt(),
                    numPheromones.toInt(), numProteins.toInt(),
                    selectedMode, enableProkaryotes, enableViruses,
                    lightIntensity, lightDiffusion, lightAngle
                )
            },
            modifier = Modifier.fillMaxWidth().height(54.dp)
        ) {
            Text("Создать и запустить мир")
        }
    }
}

private fun levelLabel3(level: Int): String = when (level) {
    0 -> "Низкое"
    1 -> "Среднее"
    else -> "Высокое"
}

private fun glowLabel(level: Int): String = when (level) {
    0 -> "Откл"
    1 -> "Низкое"
    else -> "Высокое"
}

private fun specLabel(specCode: Int): String = when (specCode) {
    1 -> "Жгутиковая (Движение)"
    2 -> "Сенсорная (Восприятие)"
    else -> "Метаболическая (Фото/Броня)"
}

@Composable
fun SimulationScreen(
    initialCamX: Float,
    initialCamY: Float,
    initialLightInt: Float,
    initialLightDiff: Float,
    initialLightAng: Float,
    onBackToMenu: () -> Unit
) {
    val isVisualMode = remember { mutableStateOf(true) }
    var targetTPS by remember { mutableStateOf(60f) }
    var timeScale by remember { mutableStateOf(1.0f) }
    var isLinkedTimeTPS by remember { mutableStateOf(true) }
    var isPanelExpanded by remember { mutableStateOf(true) }
    var showGraphicsDialog by remember { mutableStateOf(false) }

    var lightIntensity by remember { mutableStateOf(initialLightInt) }
    var lightDiffusion by remember { mutableStateOf(initialLightDiff) }
    var lightAngle by remember { mutableStateOf(initialLightAng) }

    var qualityParticles by remember { mutableStateOf(1) }
    var qualityEffects by remember { mutableStateOf(1) }
    var qualityGlow by remember { mutableStateOf(1) }
    val fpsLimit = remember { mutableStateOf(60) }

    val camX = remember { mutableStateOf(initialCamX) }
    val camY = remember { mutableStateOf(initialCamY) }
    val zoom = remember { mutableStateOf(1.0f) }
    var isFollowMode by remember { mutableStateOf(false) }

    var renderFPS by remember { mutableStateOf(0) }
    var telemetry by remember { mutableStateOf(intArrayOf(0, 0, 0, 0)) }
    var selectedDetails by remember { mutableStateOf<FloatArray?>(null) }

    // Камера: затухание увеличено до 0.85 (Пункт 4)
    var camVelX by remember { mutableStateOf(0f) }
    var camVelY by remember { mutableStateOf(0f) }

    LaunchedEffect(Unit) {
        NativeBridge.setRenderSettings(qualityParticles, qualityEffects, qualityGlow)
        while (true) {
            if (!isFollowMode && (kotlin.math.abs(camVelX) > 0.1f || kotlin.math.abs(camVelY) > 0.1f)) {
                camX.value -= camVelX / zoom.value
                camY.value += camVelY / zoom.value
                camVelX *= 0.85f // Более быстрое и естественное затухание
                camVelY *= 0.85f
            }

            telemetry = NativeBridge.getTelemetry()
            val details = NativeBridge.getSelectedCellDetails()
            selectedDetails = details
            if (details != null && isFollowMode) {
                camX.value = details[9]
                camY.value = details[10]
            }
            delay(16)
        }
    }

    Box(modifier = Modifier.fillMaxSize()) {
        AndroidView(
            factory = { context ->
                var lastTouchX = 0f
                var lastTouchY = 0f
                var touchStartNs = 0L
                var isScaling = false

                var frameCount = 0
                var lastFpsCalcNs = System.nanoTime()

                val scaleDetector = ScaleGestureDetector(context, object : ScaleGestureDetector.SimpleOnScaleGestureListener() {
                    override fun onScaleBegin(detector: ScaleGestureDetector): Boolean {
                        isScaling = true
                        return true
                    }

                    override fun onScale(detector: ScaleGestureDetector): Boolean {
                        zoom.value = (zoom.value * detector.scaleFactor).coerceIn(0.15f, 8.0f)
                        return true
                    }

                    override fun onScaleEnd(detector: ScaleGestureDetector) {
                        isScaling = false
                    }
                })

                GLSurfaceView(context).apply {
                    setEGLContextClientVersion(3)
                    setRenderer(object : GLSurfaceView.Renderer {
                        private var lastFrameNs = System.nanoTime()

                        override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
                            NativeBridge.onSurfaceCreated()
                        }
                        override fun onSurfaceChanged(gl: GL10?, width: Int, height: Int) {
                            NativeBridge.onSurfaceChanged(width, height)
                        }
                        override fun onDrawFrame(gl: GL10?) {
                            val limit = fpsLimit.value
                            if (limit > 0) {
                                val targetNs = 1_000_000_000L / limit
                                val elapsedNs = System.nanoTime() - lastFrameNs
                                val sleepMs = (targetNs - elapsedNs) / 1_000_000L
                                if (sleepMs > 1L) {
                                    try { Thread.sleep(sleepMs) } catch (_: InterruptedException) {}
                                }
                            }
                            lastFrameNs = System.nanoTime()

                            frameCount++
                            val now = System.nanoTime()
                            if (now - lastFpsCalcNs >= 500_000_000L) {
                                renderFPS = ((frameCount * 1_000_000_000L) / (now - lastFpsCalcNs)).toInt()
                                frameCount = 0
                                lastFpsCalcNs = now
                            }

                            val dt = (1.0f / targetTPS) * timeScale
                            NativeBridge.stepSimulation(dt)
                            NativeBridge.drawFrame(isVisualMode.value, zoom.value, camX.value, camY.value)
                        }
                    })
                    renderMode = GLSurfaceView.RENDERMODE_CONTINUOUSLY

                    setOnTouchListener { v, event ->
                        scaleDetector.onTouchEvent(event)
                        when (event.actionMasked) {
                            MotionEvent.ACTION_DOWN -> {
                                lastTouchX = event.x
                                lastTouchY = event.y
                                camVelX = 0f
                                camVelY = 0f
                                touchStartNs = System.nanoTime()
                            }
                            MotionEvent.ACTION_POINTER_DOWN, MotionEvent.ACTION_POINTER_UP -> {
                                val actionIdx = event.actionIndex
                                if (event.actionMasked == MotionEvent.ACTION_POINTER_UP) {
                                    val remIdx = if (actionIdx == 0) 1 else 0
                                    if (remIdx < event.pointerCount) {
                                        lastTouchX = event.getX(remIdx)
                                        lastTouchY = event.getY(remIdx)
                                    }
                                }
                            }
                            MotionEvent.ACTION_UP -> {
                                val elapsedMs = (System.nanoTime() - touchStartNs) / 1_000_000L
                                if (!isScaling && elapsedMs < 220) {
                                    val viewW = v.width.toFloat()
                                    val viewH = v.height.toFloat()
                                    val worldX = camX.value + (event.x - viewW * 0.5f) / zoom.value
                                    val worldY = camY.value - (event.y - viewH * 0.5f) / zoom.value
                                    NativeBridge.selectCellAt(worldX, worldY)
                                }
                            }
                            MotionEvent.ACTION_MOVE -> {
                                if (!isScaling && event.pointerCount == 1) {
                                    val dx = event.x - lastTouchX
                                    val dy = event.y - lastTouchY
                                    if (kotlin.math.abs(dx) > 1.5f || kotlin.math.abs(dy) > 1.5f) {
                                        isFollowMode = false
                                        camX.value -= dx / zoom.value
                                        camY.value += dy / zoom.value
                                        camVelX = dx * 0.40f
                                        camVelY = dy * 0.40f
                                    }
                                    lastTouchX = event.x
                                    lastTouchY = event.y
                                }
                            }
                        }
                        true
                    }
                }
            },
            modifier = Modifier.fillMaxSize()
        )

        // Верхний бар с FPS и вирусами
        Column(
            modifier = Modifier
                .align(Alignment.TopStart)
                .background(Color(0x99000000))
                .padding(8.dp)
        ) {
            Text(
                "FPS: $renderFPS | Тик: ${telemetry[2]} | Клетки: ${telemetry[0]} | Связи: ${telemetry[1]} | Вирусы: ${telemetry[3]}",
                color = Color.Green,
                fontSize = 12.sp
            )
            Text(
                "Режим: ${if (isVisualMode.value) "Визуальный" else "Технический"} | Зум: ${String.format(Locale.US, "%.2f", zoom.value)}x",
                color = Color.LightGray,
                fontSize = 11.sp
            )
        }

        // Инспектор клетки
        selectedDetails?.let { d ->
            Card(
                modifier = Modifier
                    .align(Alignment.BottomStart)
                    .padding(12.dp)
                    .width(270.dp),
                shape = RoundedCornerShape(12.dp),
                colors = CardDefaults.cardColors(containerColor = Color(0xDD141822))
            ) {
                Column(modifier = Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.SpaceBetween,
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Text("Клетка #${d[0].toInt()} (Орг. #${d[1].toInt()})", color = Color.Yellow, fontSize = 13.sp)
                        TextButton(onClick = {
                            NativeBridge.clearSelection()
                            isFollowMode = false
                        }) {
                            Text("✕", color = Color.Red, fontSize = 16.sp)
                        }
                    }
                    Text("Роль: ${specLabel(d[12].toInt())}", color = Color.Cyan, fontSize = 12.sp)
                    Text("Поколение: ${d[2].toInt()} | Возраст: ${d[5].toInt()} с", color = Color.White, fontSize = 12.sp)
                    Text("АТФ: ${d[3].toInt()} / ${d[4].toInt()}", color = Color.Green, fontSize = 12.sp)
                    LinearProgressIndicator(
                        progress = { (d[3] / d[4]).coerceIn(0f, 1f) },
                        modifier = Modifier.fillMaxWidth().height(6.dp),
                        color = Color.Green,
                        trackColor = Color.DarkGray
                    )
                    Text("Защита: ${(d[6]*100).toInt()}% | Фотосинтез: ${(d[7]*100).toInt()}%", color = Color.LightGray, fontSize = 11.sp)
                    if (d[13] > 0.05f) {
                        Text("Вирусная нагрузка: ${(d[13]*100).toInt()}%", color = Color.Red, fontSize = 11.sp)
                        LinearProgressIndicator(
                            progress = { d[13].coerceIn(0f, 1f) },
                            modifier = Modifier.fillMaxWidth().height(4.dp),
                            color = Color.Red,
                            trackColor = Color.DarkGray
                        )
                    }

                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.padding(top = 4.dp)) {
                        Button(
                            onClick = { isFollowMode = !isFollowMode },
                            modifier = Modifier.weight(1f),
                            colors = ButtonDefaults.buttonColors(
                                containerColor = if (isFollowMode) MaterialTheme.colorScheme.primary else Color.DarkGray
                            )
                        ) {
                            Text(if (isFollowMode) "Слежение: Вкл" else "Следить", fontSize = 11.sp)
                        }
                    }
                }
            }
        }

        // Правое меню
        Column(
            modifier = Modifier
                .align(Alignment.TopEnd)
                .width(230.dp)
                .then(if (isPanelExpanded) Modifier.fillMaxHeight() else Modifier.wrapContentHeight())
                .background(Color(0xBB000000))
                .padding(10.dp)
                .verticalScroll(rememberScrollState()),
            verticalArrangement = Arrangement.spacedBy(6.dp)
        ) {
            Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                Button(
                    onClick = { isPanelExpanded = !isPanelExpanded },
                    modifier = Modifier.weight(1f),
                    contentPadding = PaddingValues(4.dp)
                ) {
                    Text(if (isPanelExpanded) "Скрыть" else "Панель", fontSize = 12.sp)
                }
                Button(
                    onClick = onBackToMenu,
                    modifier = Modifier.weight(1f),
                    contentPadding = PaddingValues(4.dp)
                ) {
                    Text("В меню", fontSize = 12.sp)
                }
            }

            if (isPanelExpanded) {
                Button(
                    onClick = { isVisualMode.value = !isVisualMode.value },
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text(if (isVisualMode.value) "Режим: Визуальный" else "Режим: Технический")
                }

                Button(
                    onClick = { showGraphicsDialog = true },
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text("Настройки графики")
                }

                Button(
                    onClick = { NativeBridge.spawnCollisionTest() },
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text("Тест удара (спавн)")
                }

                Text("TPS: ${targetTPS.toInt()}", color = Color.White, fontSize = 13.sp)
                Slider(value = targetTPS, onValueChange = {
                    targetTPS = it
                    if (isLinkedTimeTPS) timeScale = targetTPS / 60.0f
                }, valueRange = 10f..240f)

                Text("Time Scale: ${String.format(Locale.US, "%.2f", timeScale)}x", color = Color.White, fontSize = 13.sp)
                Slider(value = timeScale, onValueChange = { timeScale = it }, valueRange = 0.1f..10.0f)

                Row(verticalAlignment = Alignment.CenterVertically) {
                    Checkbox(checked = isLinkedTimeTPS, onCheckedChange = { isLinkedTimeTPS = it })
                    Text("Связать Time/TPS", color = Color.White, fontSize = 12.sp)
                }

                HorizontalDivider(color = Color.DarkGray)
                Text("Свет: Сила ${String.format(Locale.US, "%.1f", lightIntensity)}", color = Color.LightGray, fontSize = 12.sp)
                Slider(value = lightIntensity, onValueChange = {
                    lightIntensity = it
                    NativeBridge.setLightParams(lightIntensity, lightDiffusion, lightAngle)
                }, valueRange = 0f..2f)

                Text("Диффузия света: ${String.format(Locale.US, "%.2f", lightDiffusion)}", color = Color.LightGray, fontSize = 12.sp)
                Slider(value = lightDiffusion, onValueChange = {
                    lightDiffusion = it
                    NativeBridge.setLightParams(lightIntensity, lightDiffusion, lightAngle)
                }, valueRange = 0f..1f)

                Text("Угол света: ${lightAngle.toInt()}°", color = Color.LightGray, fontSize = 12.sp)
                Slider(value = lightAngle, onValueChange = {
                    lightAngle = it
                    NativeBridge.setLightParams(lightIntensity, lightDiffusion, lightAngle)
                }, valueRange = 0f..360f)
            }
        }

        if (showGraphicsDialog) {
            Box(
                modifier = Modifier
                    .fillMaxSize()
                    .background(Color(0x99000000)),
                contentAlignment = Alignment.Center
            ) {
                Column(
                    modifier = Modifier
                        .width(340.dp)
                        .background(Color(0xFF181B24))
                        .padding(16.dp)
                        .verticalScroll(rememberScrollState()),
                    verticalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    Text("Настройки графики", color = Color.White, fontSize = 18.sp)

                    Text("Качество частиц: ${levelLabel3(qualityParticles)}", color = Color.LightGray, fontSize = 13.sp)
                    Slider(
                        value = qualityParticles.toFloat(),
                        onValueChange = {
                            qualityParticles = it.toInt()
                            NativeBridge.setRenderSettings(qualityParticles, qualityEffects, qualityGlow)
                        },
                        valueRange = 0f..2f,
                        steps = 1
                    )

                    Text("Качество эффектов: ${levelLabel3(qualityEffects)}", color = Color.LightGray, fontSize = 13.sp)
                    Slider(
                        value = qualityEffects.toFloat(),
                        onValueChange = {
                            qualityEffects = it.toInt()
                            NativeBridge.setRenderSettings(qualityParticles, qualityEffects, qualityGlow)
                        },
                        valueRange = 0f..2f,
                        steps = 1
                    )

                    Text("Свечение (Glow): ${glowLabel(qualityGlow)}", color = Color.LightGray, fontSize = 13.sp)
                    Slider(
                        value = qualityGlow.toFloat(),
                        onValueChange = {
                            qualityGlow = it.toInt()
                            NativeBridge.setRenderSettings(qualityParticles, qualityEffects, qualityGlow)
                        },
                        valueRange = 0f..2f,
                        steps = 1
                    )

                    Text("Лимит FPS: ${fpsLimit.value}", color = Color.LightGray, fontSize = 13.sp)
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        listOf(30, 60, 120).forEach { fps ->
                            Button(
                                onClick = { fpsLimit.value = fps },
                                modifier = Modifier.weight(1f),
                                colors = ButtonDefaults.buttonColors(
                                    containerColor = if (fpsLimit.value == fps) MaterialTheme.colorScheme.primary else Color.DarkGray
                                )
                            ) {
                                Text("$fps")
                            }
                        }
                    }

                    Button(
                        onClick = { showGraphicsDialog = false },
                        modifier = Modifier.fillMaxWidth()
                    ) {
                        Text("Закрыть")
                    }
                }
            }
        }
    }
}
