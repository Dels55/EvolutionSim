package com.evolution.sim

import android.content.Context
import android.opengl.GLSurfaceView
import android.os.Bundle
import android.view.MotionEvent
import android.view.ScaleGestureDetector
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.viewinterop.AndroidView
import kotlinx.coroutines.delay
import java.io.File
import java.util.Locale
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10
import kotlin.math.abs
import kotlin.math.hypot
import kotlin.math.max
import kotlin.math.min
import kotlin.math.sin
import kotlin.math.cos

data class CellTemplate(
    val name: String,
    val spec: Int,
    val radius: Float,
    val hardness: Float,
    val photoRatio: Float,
    val toxinLevel: Float,
    val mutationMod: Float,
    val divisionAngle: Float,
    val detachChild: Boolean,
    val r: Float,
    val g: Float,
    val b: Float
)

data class EditorCell(
    val id: Int,
    var x: Float,
    var y: Float,
    var spec: Int,
    var radius: Float,
    var hardness: Float,
    var photoRatio: Float,
    var toxinLevel: Float,
    var mutationMod: Float,
    var divisionAngle: Float,
    var detachChild: Boolean,
    var r: Float,
    var g: Float,
    var b: Float
)

data class EditorBone(
    val idxA: Int,
    val idxB: Int,
    val type: Int
)

fun loadCellTemplates(context: Context): List<CellTemplate> {
    val f = File(context.filesDir, "cell_templates.txt")
    if (!f.exists()) return emptyList()
    return f.readLines().mapNotNull { line ->
        val parts = line.split("|")
        if (parts.size < 11) return@mapNotNull null
        try {
            CellTemplate(
                parts[0], parts[1].toInt(), parts[2].toFloat(), parts[3].toFloat(),
                parts[4].toFloat(), parts[5].toFloat(), parts[6].toFloat(), parts[7].toFloat(),
                parts[8].toBoolean(), parts[9].toFloat(), parts[10].toFloat(), parts[11].toFloat()
            )
        } catch (_: Exception) { null }
    }
}

fun saveCellTemplates(context: Context, list: List<CellTemplate>) {
    val f = File(context.filesDir, "cell_templates.txt")
    f.writeText(list.joinToString("\n") {
        "${it.name.replace("|", "_")}|${it.spec}|${it.radius}|${it.hardness}|${it.photoRatio}|${it.toxinLevel}|${it.mutationMod}|${it.divisionAngle}|${it.detachChild}|${it.r}|${it.g}|${it.b}"
    })
}

fun getSavedWorlds(context: Context): List<File> {
    val dir = File(context.filesDir, "saves")
    if (!dir.exists()) return emptyList()
    return dir.listFiles { f -> f.isFile && f.name.endsWith(".evoworld") }?.sortedByDescending { it.lastModified() } ?: emptyList()
}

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
                    StartConfigScreen(
                        onStartSimulation = { w, h, step, maxCells, pher, prot, mode, prok, vir, lInt, lDiff, lAng ->
                            worldW = w
                            worldH = h
                            initLightInt = lInt
                            initLightDiff = lDiff
                            initLightAng = lAng
                            NativeBridge.initSimulation(w, h, step, maxCells, pher, prot, mode, prok, vir, lInt, lDiff, lAng)
                            isSimRunning = true
                        },
                        onLoadWorld = { path ->
                            if (NativeBridge.loadWorldFromFile(path)) {
                                val info = NativeBridge.getWorldInfo()
                                worldW = info[0]
                                worldH = info[1]
                                initLightInt = info[2]
                                initLightDiff = info[3]
                                initLightAng = info[4]
                                isSimRunning = true
                            }
                        }
                    )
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
    ) -> Unit,
    onLoadWorld: (String) -> Unit
) {
    val context = LocalContext.current
    var savedWorlds by remember { mutableStateOf(getSavedWorlds(context)) }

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

        if (savedWorlds.isNotEmpty()) {
            Text("Загрузить сохранённый мир:", color = Color.Cyan, fontSize = 14.sp)
            LazyRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                itemsIndexed(savedWorlds) { _, file ->
                    Card(colors = CardDefaults.cardColors(containerColor = Color(0xFF1D2332))) {
                        Row(
                            verticalAlignment = Alignment.CenterVertically,
                            modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp)
                        ) {
                            Text(
                                text = file.nameWithoutExtension,
                                color = Color.White,
                                fontSize = 13.sp,
                                modifier = Modifier.clickable { onLoadWorld(file.absolutePath) }
                            )
                            Spacer(Modifier.width(8.dp))
                            Button(
                                onClick = { onLoadWorld(file.absolutePath) },
                                contentPadding = PaddingValues(horizontal = 8.dp, vertical = 2.dp),
                                modifier = Modifier.height(28.dp)
                            ) {
                                Text("Открыть", fontSize = 11.sp)
                            }
                            Spacer(Modifier.width(4.dp))
                            TextButton(
                                onClick = {
                                    file.delete()
                                    savedWorlds = getSavedWorlds(context)
                                },
                                contentPadding = PaddingValues(2.dp),
                                modifier = Modifier.height(28.dp)
                            ) {
                                Text("✕", color = Color.Red, fontSize = 13.sp)
                            }
                        }
                    }
                }
            }
            HorizontalDivider(color = Color.DarkGray)
        }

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
            Text("Создать и запустить новый мир")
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
    3 -> "Хищник (Фагоцитоз)"
    else -> "Метаболическая (Фото/Броня)"
}

private fun brushLabel(toolId: Int): String = when (toolId) {
    0 -> "Камера"
    1 -> "Органика"
    2 -> "Кальций"
    3 -> "Натрий"
    4 -> "Кислород"
    5 -> "Азот"
    6 -> "Феромон"
    7 -> "Белок"
    8 -> "Нагрев (+°C)"
    9 -> "Холод (-°C)"
    10 -> "Ластик клеток"
    11 -> "Стена/Земля"
    12 -> "Подв. блок"
    13 -> "Радиация"
    14 -> "Ластик структур"
    else -> "Кисть"
}

@Composable
fun OrganismPreview(previewData: FloatArray?) {
    Canvas(
        modifier = Modifier
            .size(44.dp)
            .background(Color(0xFF0E121B), RoundedCornerShape(6.dp))
    ) {
        if (previewData == null || previewData.isEmpty()) return@Canvas
        val cellCount = previewData[0].toInt()
        if (cellCount <= 0) return@Canvas

        var minX = Float.MAX_VALUE
        var maxX = -Float.MAX_VALUE
        var minY = Float.MAX_VALUE
        var maxY = -Float.MAX_VALUE

        for (i in 0 until cellCount) {
            val idx = 1 + i * 6
            val x = previewData[idx]
            val y = previewData[idx + 1]
            val rad = previewData[idx + 2]
            minX = min(minX, x - rad)
            maxX = max(maxX, x + rad)
            minY = min(minY, y - rad)
            maxY = max(maxY, y + rad)
        }

        val span = max(1f, max(maxX - minX, maxY - minY))
        val cx = (minX + maxX) * 0.5f
        val cy = (minY + maxY) * 0.5f
        val scale = (size.minDimension * 0.78f) / span
        val center = Offset(size.width * 0.5f, size.height * 0.5f)

        val boneOffset = 1 + cellCount * 6
        if (boneOffset < previewData.size) {
            val boneCount = previewData[boneOffset].toInt()
            for (b in 0 until boneCount) {
                val bi = boneOffset + 1 + b * 2
                val idxA = previewData[bi].toInt()
                val idxB = previewData[bi + 1].toInt()
                if (idxA in 0 until cellCount && idxB in 0 until cellCount) {
                    val ax = center.x + (previewData[1 + idxA * 6] - cx) * scale
                    val ay = center.y - (previewData[1 + idxA * 6 + 1] - cy) * scale
                    val bx = center.x + (previewData[1 + idxB * 6] - cx) * scale
                    val by = center.y - (previewData[1 + idxB * 6 + 1] - cy) * scale
                    drawLine(Color.LightGray, Offset(ax, ay), Offset(bx, by), strokeWidth = 1.5f)
                }
            }
        }

        for (i in 0 until cellCount) {
            val idx = 1 + i * 6
            val x = center.x + (previewData[idx] - cx) * scale
            val y = center.y - (previewData[idx + 1] - cy) * scale
            val r = max(2.2f, previewData[idx + 2] * scale)
            val col = Color(previewData[idx + 3], previewData[idx + 4], previewData[idx + 5])
            drawCircle(col, radius = r, center = Offset(x, y))
        }
    }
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
    val context = LocalContext.current
    val isVisualMode = remember { mutableStateOf(true) }
    var targetTPS by remember { mutableStateOf(60f) }
    var timeScale by remember { mutableStateOf(1.0f) }
    var isLinkedTimeTPS by remember { mutableStateOf(true) }
    var isPanelExpanded by remember { mutableStateOf(true) }
    var showGraphicsDialog by remember { mutableStateOf(false) }

    var isBottomDrawerOpen by remember { mutableStateOf(false) }
    var bottomTab by remember { mutableStateOf(0) }
    var savedNames by remember { mutableStateOf(arrayOf<String>()) }
    var savedPreviews by remember { mutableStateOf<List<FloatArray?>>(emptyList()) }
    var saveNameInput by remember { mutableStateOf("") }
    var showSaveDialog by remember { mutableStateOf(false) }
    var showSaveWorldDialog by remember { mutableStateOf(false) }
    var worldSaveName by remember { mutableStateOf("MyWorld") }
    var showOrgEditor by remember { mutableStateOf(false) }

    // Климатический цикл
    var enableClimate by remember { mutableStateOf(false) }
    var climateMinT by remember { mutableStateOf(10f) }
    var climateMaxT by remember { mutableStateOf(45f) }
    var climatePeriod by remember { mutableStateOf(120f) }

    // Параметры кисти
    val activeBrush = remember { mutableStateOf(0) }
    val brushRadius = remember { mutableStateOf(30f) }
    val brushAmount = remember { mutableStateOf(1.5f) }
    val brushChannel = remember { mutableStateOf(0) }
    val brushMass = remember { mutableStateOf(20f) }
    val brushRadPower = remember { mutableStateOf(2.0f) }
    val brushHalfLife = remember { mutableStateOf(0f) }
    var currentTouchPos by remember { mutableStateOf<Offset?>(null) }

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
    var ecoStats by remember { mutableStateOf(floatArrayOf(0f, 0f, 0f, 0f, 0f, 0f)) }
    var selectedDetails by remember { mutableStateOf<FloatArray?>(null) }

    // График экосистемы
    var showChartDialog by remember { mutableStateOf(false) }
    val chartHistory = remember { mutableStateOf(mutableListOf<FloatArray>()) }
    var showMetricCells by remember { mutableStateOf(true) }
    var showMetricPred by remember { mutableStateOf(true) }
    var showMetricVir by remember { mutableStateOf(false) }
    var showMetricAge by remember { mutableStateOf(false) }

    var camVelX by remember { mutableStateOf(0f) }
    var camVelY by remember { mutableStateOf(0f) }

    fun refreshCatalog() {
        val names = NativeBridge.getSavedOrganismNames()
        savedNames = names
        savedPreviews = names.indices.map { NativeBridge.getSavedOrganismPreview(it) }
    }

    LaunchedEffect(Unit) {
        NativeBridge.setRenderSettings(qualityParticles, qualityEffects, qualityGlow)
        refreshCatalog()
        while (true) {
            if (!isFollowMode && (abs(camVelX) > 0.1f || abs(camVelY) > 0.1f)) {
                camX.value -= camVelX / zoom.value
                camY.value += camVelY / zoom.value
                camVelX *= 0.85f
                camVelY *= 0.85f
            }

            telemetry = NativeBridge.getTelemetry()
            ecoStats = NativeBridge.getEcosystemStats()

            // Накапливаем историю графика (до 120 точек)
            val currentPoint = floatArrayOf(
                telemetry[0].toFloat(), // Клетки
                ecoStats[3].toFloat(),  // Хищники
                telemetry[3].toFloat(), // Вирусы
                ecoStats[4].toFloat()   // Возраст
            )
            val list = chartHistory.value
            list.add(currentPoint)
            if (list.size > 120) list.removeAt(0)

            val details = NativeBridge.getSelectedCellDetails()
            selectedDetails = details
            if (details != null && isFollowMode) {
                camX.value = details[9]
                camY.value = details[10]
            }
            delay(1000) // обновление графика раз в секунду
        }
    }

    Box(modifier = Modifier.fillMaxSize()) {
        AndroidView(
            factory = { ctx ->
                var lastTouchX = 0f
                var lastTouchY = 0f
                var touchStartNs = 0L
                var isScaling = false

                var frameCount = 0
                var lastFpsCalcNs = System.nanoTime()

                val scaleDetector = ScaleGestureDetector(ctx, object : ScaleGestureDetector.SimpleOnScaleGestureListener() {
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

                GLSurfaceView(ctx).apply {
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
                        val tool = activeBrush.value

                        fun toWorld(sx: Float, sy: Float): Pair<Float, Float> {
                            val wx = camX.value + (sx - v.width * 0.5f) / zoom.value
                            val wy = camY.value - (sy - v.height * 0.5f) / zoom.value
                            return wx to wy
                        }

                        when (event.actionMasked) {
                            MotionEvent.ACTION_DOWN -> {
                                lastTouchX = event.x
                                lastTouchY = event.y
                                camVelX = 0f
                                camVelY = 0f
                                touchStartNs = System.nanoTime()
                                if (tool != 0) currentTouchPos = Offset(event.x, event.y)
                                if (tool != 0 && event.pointerCount == 1) {
                                    val (wx, wy) = toWorld(event.x, event.y)
                                    NativeBridge.applyBrush(
                                        tool, wx, wy, brushRadius.value, brushAmount.value,
                                        brushChannel.value, brushMass.value, brushRadPower.value, brushHalfLife.value
                                    )
                                }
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
                                currentTouchPos = null
                                val elapsedMs = (System.nanoTime() - touchStartNs) / 1_000_000L
                                if (tool == 0 && !isScaling && elapsedMs < 220) {
                                    val (wx, wy) = toWorld(event.x, event.y)
                                    NativeBridge.selectCellAt(wx, wy)
                                }
                            }
                            MotionEvent.ACTION_MOVE -> {
                                if (tool != 0) currentTouchPos = Offset(event.x, event.y)
                                if (!isScaling && event.pointerCount == 1) {
                                    if (tool != 0) {
                                        val (wx, wy) = toWorld(event.x, event.y)
                                        NativeBridge.applyBrush(
                                            tool, wx, wy, brushRadius.value, brushAmount.value,
                                            brushChannel.value, brushMass.value, brushRadPower.value, brushHalfLife.value
                                        )
                                    } else {
                                        val dx = event.x - lastTouchX
                                        val dy = event.y - lastTouchY
                                        if (abs(dx) > 1.5f || abs(dy) > 1.5f) {
                                            isFollowMode = false
                                            camX.value -= dx / zoom.value
                                            camY.value += dy / zoom.value
                                            camVelX = dx * 0.40f
                                            camVelY = dy * 0.40f
                                        }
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

        // Постоянный индикатор области кисти во время проведения пальцем
        currentTouchPos?.let { pos ->
            if (activeBrush.value != 0) {
                Canvas(modifier = Modifier.fillMaxSize()) {
                    drawCircle(
                        color = Color.Cyan.copy(alpha = 0.5f),
                        radius = brushRadius.value * zoom.value,
                        center = pos,
                        style = Stroke(width = 2.5f)
                    )
                }
            }
        }

        // Телеметрия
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
                "Режим: ${if (isVisualMode.value) "Визуальный" else "Технический"} | Зум: ${String.format(Locale.US, "%.2f", zoom.value)}x | Инструмент: ${brushLabel(activeBrush.value)}",
                color = Color.LightGray,
                fontSize = 11.sp
            )
        }

        // Инспектор клетки
        selectedDetails?.let { d ->
            Card(
                modifier = Modifier
                    .align(Alignment.BottomStart)
                    .padding(start = 12.dp, bottom = if (isBottomDrawerOpen) 185.dp else 56.dp)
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
                    Text("Защита: ${(d[6]*100).toInt()}% | Токсин: ${(d[14]*100).toInt()}%", color = Color.LightGray, fontSize = 11.sp)
                    Text("Мутаб.: ${(d[15] * 100).toInt()}%", color = Color.Magenta, fontSize = 11.sp)
                    if (d[13] > 0.05f) {
                        Text("Вирусная нагрузка: ${(d[13]*100).toInt()}%", color = Color.Red, fontSize = 11.sp)
                    }

                    Row(horizontalArrangement = Arrangement.spacedBy(6.dp), modifier = Modifier.padding(top = 4.dp)) {
                        Button(
                            onClick = { isFollowMode = !isFollowMode },
                            modifier = Modifier.weight(1f),
                            contentPadding = PaddingValues(2.dp),
                            colors = ButtonDefaults.buttonColors(
                                containerColor = if (isFollowMode) MaterialTheme.colorScheme.primary else Color.DarkGray
                            )
                        ) {
                            Text(if (isFollowMode) "Слежение: Вкл" else "Следить", fontSize = 11.sp)
                        }
                        Button(
                            onClick = {
                                saveNameInput = "Organism_${d[1].toInt()}"
                                showSaveDialog = true
                            },
                            modifier = Modifier.weight(1f),
                            contentPadding = PaddingValues(2.dp),
                            colors = ButtonDefaults.buttonColors(containerColor = Color(0xFF335577))
                        ) {
                            Text("Сохранить", fontSize = 11.sp)
                        }
                    }
                }
            }
        }

        // Правая боковая панель
        Column(
            modifier = Modifier
                .align(Alignment.TopEnd)
                .width(235.dp)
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
                    onClick = { showChartDialog = true },
                    colors = ButtonDefaults.buttonColors(containerColor = Color(0xFF3A506B)),
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text("График экосистемы")
                }

                Button(
                    onClick = { showSaveWorldDialog = true },
                    colors = ButtonDefaults.buttonColors(containerColor = Color(0xFF285544)),
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text("Сохранить мир")
                }

                Button(
                    onClick = { NativeBridge.triggerOutbreak() },
                    colors = ButtonDefaults.buttonColors(containerColor = Color(0xFF882233)),
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text("Вброс вируса")
                }

                Button(
                    onClick = { NativeBridge.spawnCollisionTest() },
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Text("Тест удара (спавн)")
                }

                HorizontalDivider(color = Color.DarkGray)
                Text("Климатический цикл:", color = Color.Yellow, fontSize = 12.sp)
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Checkbox(checked = enableClimate, onCheckedChange = {
                        enableClimate = it
                        NativeBridge.setClimateParams(enableClimate, climateMinT, climateMaxT, climatePeriod)
                    })
                    Text("Включить цикл", color = Color.White, fontSize = 11.sp)
                }
                if (enableClimate) {
                    Text("Мин/Макс T: ${climateMinT.toInt()}°C .. ${climateMaxT.toInt()}°C", color = Color.LightGray, fontSize = 10.sp)
                    RangeSlider(
                        value = climateMinT..climateMaxT,
                        onValueChange = { range ->
                            climateMinT = range.start
                            climateMaxT = range.endInclusive
                            NativeBridge.setClimateParams(enableClimate, climateMinT, climateMaxT, climatePeriod)
                        },
                        valueRange = 0f..80f
                    )
                    Text("Период: ${climatePeriod.toInt()} с", color = Color.LightGray, fontSize = 10.sp)
                    Slider(
                        value = climatePeriod,
                        onValueChange = {
                            climatePeriod = it
                            NativeBridge.setClimateParams(enableClimate, climateMinT, climateMaxT, climatePeriod)
                        },
                        valueRange = 20f..300f
                    )
                }

                HorizontalDivider(color = Color.DarkGray)
                Text("Статистика экосистемы:", color = Color.Yellow, fontSize = 13.sp)
                Text("Фотосинтетики/Броня: ${ecoStats[0].toInt()}", color = Color.Green, fontSize = 11.sp)
                Text("Хищники: ${ecoStats[3].toInt()}", color = Color.Red, fontSize = 11.sp)
                Text("Жгутиковые: ${ecoStats[1].toInt()}", color = Color.Yellow, fontSize = 11.sp)
                Text("Сенсорные: ${ecoStats[2].toInt()}", color = Color.Cyan, fontSize = 11.sp)
                Text("Ср. возраст: ${String.format(Locale.US, "%.1f", ecoStats[4])} с", color = Color.LightGray, fontSize = 11.sp)
                Text("Макс. поколение: ${ecoStats[5].toInt()}", color = Color.White, fontSize = 11.sp)

                HorizontalDivider(color = Color.DarkGray)
                Text("TPS: ${targetTPS.toInt()}", color = Color.White, fontSize = 12.sp)
                Slider(value = targetTPS, onValueChange = {
                    targetTPS = it
                    if (isLinkedTimeTPS) timeScale = targetTPS / 60.0f
                }, valueRange = 10f..240f)

                Text("Time Scale: ${String.format(Locale.US, "%.2f", timeScale)}x", color = Color.White, fontSize = 12.sp)
                Slider(value = timeScale, onValueChange = { timeScale = it }, valueRange = 0.1f..10.0f)

                Row(verticalAlignment = Alignment.CenterVertically) {
                    Checkbox(checked = isLinkedTimeTPS, onCheckedChange = { isLinkedTimeTPS = it })
                    Text("Связать Time/TPS", color = Color.White, fontSize = 11.sp)
                }

                HorizontalDivider(color = Color.DarkGray)
                Text("Свет: Сила ${String.format(Locale.US, "%.1f", lightIntensity)}", color = Color.LightGray, fontSize = 11.sp)
                Slider(value = lightIntensity, onValueChange = {
                    lightIntensity = it
                    NativeBridge.setLightParams(lightIntensity, lightDiffusion, lightAngle)
                }, valueRange = 0f..2f)

                Text("Диффузия света: ${String.format(Locale.US, "%.2f", lightDiffusion)}", color = Color.LightGray, fontSize = 11.sp)
                Slider(value = lightDiffusion, onValueChange = {
                    lightDiffusion = it
                    NativeBridge.setLightParams(lightIntensity, lightDiffusion, lightAngle)
                }, valueRange = 0f..1f)

                Text("Угол света: ${lightAngle.toInt()}°", color = Color.LightGray, fontSize = 11.sp)
                Slider(value = lightAngle, onValueChange = {
                    lightAngle = it
                    NativeBridge.setLightParams(lightIntensity, lightDiffusion, lightAngle)
                }, valueRange = 0f..360f)

                Spacer(modifier = Modifier.height(130.dp))
            }
        }

        // Нижняя выдвижная панель
        Column(
            modifier = Modifier
                .align(Alignment.BottomCenter)
                .fillMaxWidth()
                .background(Color(0xEE161A24))
                .padding(horizontal = 12.dp, vertical = 4.dp)
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                    Button(
                        onClick = { bottomTab = 0; isBottomDrawerOpen = true },
                        colors = ButtonDefaults.buttonColors(
                            containerColor = if (bottomTab == 0 && isBottomDrawerOpen) MaterialTheme.colorScheme.primary else Color(0xFF283044)
                        ),
                        contentPadding = PaddingValues(horizontal = 10.dp, vertical = 4.dp),
                        modifier = Modifier.height(32.dp)
                    ) {
                        Text("Существа (${savedNames.size})", fontSize = 11.sp)
                    }
                    Button(
                        onClick = { bottomTab = 1; isBottomDrawerOpen = true },
                        colors = ButtonDefaults.buttonColors(
                            containerColor = if (bottomTab == 1 && isBottomDrawerOpen) MaterialTheme.colorScheme.primary else Color(0xFF283044)
                        ),
                        contentPadding = PaddingValues(horizontal = 10.dp, vertical = 4.dp),
                        modifier = Modifier.height(32.dp)
                    ) {
                        Text("Кисти мира", fontSize = 11.sp)
                    }
                    Button(
                        onClick = { showOrgEditor = true },
                        colors = ButtonDefaults.buttonColors(containerColor = Color(0xFF3A5A40)),
                        contentPadding = PaddingValues(horizontal = 10.dp, vertical = 4.dp),
                        modifier = Modifier.height(32.dp)
                    ) {
                        Text("+ Конструктор", fontSize = 11.sp)
                    }
                }
                TextButton(onClick = { isBottomDrawerOpen = !isBottomDrawerOpen }) {
                    Text(if (isBottomDrawerOpen) "Свернуть ▼" else "Открыть ▲", color = Color.Cyan, fontSize = 12.sp)
                }
            }

            if (isBottomDrawerOpen) {
                if (bottomTab == 0) {
                    if (savedNames.isEmpty()) {
                        Text("Нет сохранённых существ. Выберите клетку и нажмите «Сохранить» или откройте «+ Конструктор».", color = Color.Gray, fontSize = 11.sp, modifier = Modifier.padding(vertical = 8.dp))
                    } else {
                        LazyRow(
                            horizontalArrangement = Arrangement.spacedBy(8.dp),
                            modifier = Modifier.fillMaxWidth().padding(vertical = 4.dp)
                        ) {
                            itemsIndexed(savedNames) { index, name ->
                                Card(
                                    colors = CardDefaults.cardColors(containerColor = Color(0xFF22293A)),
                                    shape = RoundedCornerShape(8.dp)
                                ) {
                                    Row(
                                        verticalAlignment = Alignment.CenterVertically,
                                        modifier = Modifier.padding(6.dp),
                                        horizontalArrangement = Arrangement.spacedBy(6.dp)
                                    ) {
                                        OrganismPreview(savedPreviews.getOrNull(index))
                                        Column(verticalArrangement = Arrangement.spacedBy(2.dp)) {
                                            Text(name, color = Color.White, fontSize = 11.sp)
                                            Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                                                Button(
                                                    onClick = { NativeBridge.spawnSavedOrganism(index, camX.value, camY.value) },
                                                    contentPadding = PaddingValues(horizontal = 8.dp, vertical = 2.dp),
                                                    modifier = Modifier.height(26.dp)
                                                ) {
                                                    Text("Спавн", fontSize = 10.sp)
                                                }
                                                Button(
                                                    onClick = {
                                                        NativeBridge.deleteSavedOrganism(index)
                                                        refreshCatalog()
                                                    },
                                                    colors = ButtonDefaults.buttonColors(containerColor = Color(0xFF772222)),
                                                    contentPadding = PaddingValues(horizontal = 6.dp, vertical = 2.dp),
                                                    modifier = Modifier.height(26.dp)
                                                ) {
                                                    Text("Удалить", fontSize = 10.sp)
                                                }
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                } else {
                    Column(verticalArrangement = Arrangement.spacedBy(4.dp), modifier = Modifier.padding(vertical = 4.dp)) {
                        val tools = listOf(
                            0 to "Камера", 1 to "Органика", 2 to "Кальций", 3 to "Натрий",
                            4 to "Кислород", 5 to "Азот", 6 to "Феромон", 7 to "Белок",
                            8 to "Нагрев", 9 to "Холод", 10 to "Ластик клеток",
                            11 to "Стена", 12 to "Подв. блок", 13 to "Радиация", 14 to "Ластик структур"
                        )
                        Row(
                            horizontalArrangement = Arrangement.spacedBy(6.dp),
                            modifier = Modifier.fillMaxWidth().horizontalScroll(rememberScrollState())
                        ) {
                            tools.forEach { (id, label) ->
                                Button(
                                    onClick = { activeBrush.value = id },
                                    colors = ButtonDefaults.buttonColors(
                                        containerColor = if (activeBrush.value == id) MaterialTheme.colorScheme.primary else Color(0xFF2B3245)
                                    ),
                                    contentPadding = PaddingValues(horizontal = 8.dp, vertical = 2.dp),
                                    modifier = Modifier.height(28.dp)
                                ) {
                                    Text(label, fontSize = 10.sp)
                                }
                            }
                        }
                        if (activeBrush.value != 0) {
                            Row(
                                horizontalArrangement = Arrangement.spacedBy(10.dp),
                                verticalAlignment = Alignment.CenterVertically,
                                modifier = Modifier.fillMaxWidth()
                            ) {
                                Column(modifier = Modifier.weight(1f)) {
                                    Text("Радиус: ${brushRadius.value.toInt()}", color = Color.LightGray, fontSize = 10.sp)
                                    Slider(value = brushRadius.value, onValueChange = { brushRadius.value = it }, valueRange = 10f..120f)
                                }
                                when (activeBrush.value) {
                                    6, 7 -> {
                                        Column(modifier = Modifier.weight(1f)) {
                                            Text("Канал: ${brushChannel.value}", color = Color.LightGray, fontSize = 10.sp)
                                            Slider(value = brushChannel.value.toFloat(), onValueChange = { brushChannel.value = it.toInt() }, valueRange = 0f..15f)
                                        }
                                    }
                                    12 -> {
                                        Column(modifier = Modifier.weight(1f)) {
                                            Text("Масса блока: ${brushMass.value.toInt()}", color = Color.LightGray, fontSize = 10.sp)
                                            Slider(value = brushMass.value, onValueChange = { brushMass.value = it }, valueRange = 1f..100f)
                                        }
                                    }
                                    13 -> {
                                        Column(modifier = Modifier.weight(1f)) {
                                            Text("Мощность: ${String.format(Locale.US, "%.1f", brushRadPower.value)}", color = Color.Green, fontSize = 10.sp)
                                            Slider(value = brushRadPower.value, onValueChange = { brushRadPower.value = it }, valueRange = 0.2f..10f)
                                        }
                                        Column(modifier = Modifier.weight(1f)) {
                                            val hlText = if (brushHalfLife.value <= 0.5f) "Вечно" else "${brushHalfLife.value.toInt()} с"
                                            Text("Полураспад: $hlText", color = Color.Yellow, fontSize = 10.sp)
                                            Slider(value = brushHalfLife.value, onValueChange = { brushHalfLife.value = it }, valueRange = 0f..180f)
                                        }
                                    }
                                    else -> {
                                        Column(modifier = Modifier.weight(1f)) {
                                            Text("Сила кисти: ${String.format(Locale.US, "%.1f", brushAmount.value)}", color = Color.LightGray, fontSize = 10.sp)
                                            Slider(value = brushAmount.value, onValueChange = { brushAmount.value = it }, valueRange = 0.2f..10f)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // Диалог графика экосистемы
        if (showChartDialog) {
            Box(
                modifier = Modifier
                    .fillMaxSize()
                    .background(Color(0xAA000000)),
                contentAlignment = Alignment.Center
            ) {
                Card(
                    modifier = Modifier.width(360.dp).padding(16.dp),
                    colors = CardDefaults.cardColors(containerColor = Color(0xFF161B26))
                ) {
                    Column(modifier = Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        Text("График экосистемы", color = Color.Yellow, fontSize = 16.sp)

                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            Row(verticalAlignment = Alignment.CenterVertically) {
                                Checkbox(checked = showMetricCells, onCheckedChange = { showMetricCells = it })
                                Text("Клетки", color = Color.Green, fontSize = 11.sp)
                            }
                            Row(verticalAlignment = Alignment.CenterVertically) {
                                Checkbox(checked = showMetricPred, onCheckedChange = { showMetricPred = it })
                                Text("Хищники", color = Color.Red, fontSize = 11.sp)
                            }
                            Row(verticalAlignment = Alignment.CenterVertically) {
                                Checkbox(checked = showMetricVir, onCheckedChange = { showMetricVir = it })
                                Text("Вирусы", color = Color.Cyan, fontSize = 11.sp)
                            }
                        }

                        Canvas(
                            modifier = Modifier
                                .fillMaxWidth()
                                .height(180.dp)
                                .background(Color(0xFF090C12), RoundedCornerShape(6.dp))
                                .padding(8.dp)
                        ) {
                            val history = chartHistory.value
                            if (history.size < 2) return@Canvas

                            var maxVal = 10f
                            for (pt in history) {
                                if (showMetricCells) maxVal = max(maxVal, pt[0])
                                if (showMetricPred) maxVal = max(maxVal, pt[1])
                                if (showMetricVir) maxVal = max(maxVal, pt[2])
                            }

                            val stepX = size.width / (history.size - 1).coerceAtLeast(1)

                            fun drawLineMetric(metricIdx: Int, color: Color) {
                                var prevX = 0f
                                var prevY = size.height
                                history.forEachIndexed { i, pt ->
                                    val x = i * stepX
                                    val y = size.height - (pt[metricIdx] / maxVal) * size.height
                                    if (i > 0) {
                                        drawLine(color, Offset(prevX, prevY), Offset(x, y), strokeWidth = 2f)
                                    }
                                    prevX = x
                                    prevY = y
                                }
                            }

                            if (showMetricCells) drawLineMetric(0, Color.Green)
                            if (showMetricPred) drawLineMetric(1, Color.Red)
                            if (showMetricVir) drawLineMetric(2, Color.Cyan)
                        }

                        Button(
                            onClick = { showChartDialog = false },
                            modifier = Modifier.fillMaxWidth()
                        ) {
                            Text("Закрыть")
                        }
                    }
                }
            }
        }

        // Диалоги сохранения
        if (showSaveDialog) {
            AlertDialog(
                onDismissRequest = { showSaveDialog = false },
                title = { Text("Сохранить организм") },
                text = {
                    OutlinedTextField(
                        value = saveNameInput,
                        onValueChange = { saveNameInput = it },
                        label = { Text("Имя существа") }
                    )
                },
                confirmButton = {
                    Button(onClick = {
                        selectedDetails?.let {
                            NativeBridge.saveOrganism(it[0].toInt(), saveNameInput)
                            refreshCatalog()
                        }
                        showSaveDialog = false
                    }) {
                        Text("Сохранить")
                    }
                },
                dismissButton = {
                    TextButton(onClick = { showSaveDialog = false }) { Text("Отмена") }
                }
            )
        }

        if (showSaveWorldDialog) {
            AlertDialog(
                onDismissRequest = { showSaveWorldDialog = false },
                title = { Text("Сохранить мир") },
                text = {
                    OutlinedTextField(
                        value = worldSaveName,
                        onValueChange = { worldSaveName = it },
                        label = { Text("Название файла сохранения") }
                    )
                },
                confirmButton = {
                    Button(onClick = {
                        val dir = File(context.filesDir, "saves").apply { mkdirs() }
                        val safeName = worldSaveName.replace(Regex("[^a-zA-Z0-9_а-яА-Я-]"), "_").ifBlank { "World" }
                        val file = File(dir, "$safeName.evoworld")
                        NativeBridge.saveWorldToFile(file.absolutePath)
                        showSaveWorldDialog = false
                    }) {
                        Text("Сохранить")
                    }
                },
                dismissButton = {
                    TextButton(onClick = { showSaveWorldDialog = false }) { Text("Отмена") }
                }
            )
        }

        if (showOrgEditor) {
            OrganismEditorOverlay(
                onClose = { showOrgEditor = false },
                onSaved = {
                    refreshCatalog()
                    showOrgEditor = false
                    isBottomDrawerOpen = true
                    bottomTab = 0
                }
            )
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

@Composable
fun OrganismEditorOverlay(
    onClose: () -> Unit,
    onSaved: () -> Unit
) {
    val context = LocalContext.current
    var orgName by remember { mutableStateOf("MyCreature") }

    // 0 = Добавить, 1 = Связать, 2 = Настроить, 3 = Удалить, 4 = Переместить
    var editorTool by remember { mutableStateOf(0) }
    var bondType by remember { mutableStateOf(0) }

    val builtInTemplates = remember {
        listOf(
            CellTemplate("Метаб.", 0, 13f, 0.2f, 0.8f, 0.1f, 0.0f, 0.0f, true, 0.25f, 0.85f, 0.35f),
            CellTemplate("Жгутик", 1, 13f, 0.2f, 0.1f, 0.05f, 0.0f, 0.0f, true, 0.85f, 0.80f, 0.25f),
            CellTemplate("Сенсор", 2, 13f, 0.2f, 0.2f, 0.05f, 0.0f, 0.0f, true, 0.35f, 0.75f, 0.95f),
            CellTemplate("Хищник", 3, 14f, 0.3f, 0.05f, 0.05f, 0.0f, 0.0f, true, 0.95f, 0.22f, 0.28f)
        )
    }
    var customTemplates by remember { mutableStateOf(loadCellTemplates(context)) }
    var activeTemplate by remember { mutableStateOf(builtInTemplates[0]) }

    val cells = remember { mutableStateListOf<EditorCell>() }
    val bones = remember { mutableStateListOf<EditorBone>() }
    var nextCellId by remember { mutableStateOf(1) }

    // Undo / Redo стеки
    val undoStack = remember { mutableStateListOf<Pair<List<EditorCell>, List<EditorBone>>>() }
    val redoStack = remember { mutableStateListOf<Pair<List<EditorCell>, List<EditorBone>>>() }

    fun recordHistory() {
        undoStack.add(cells.map { it.copy() } to bones.map { it.copy() })
        redoStack.clear()
    }

    var linkSourceIdx by remember { mutableStateOf(-1) }
    var selectedCellIdx by remember { mutableStateOf(-1) }
    var draggingCellIdx by remember { mutableStateOf(-1) }
    var showSaveCellDialog by remember { mutableStateOf(false) }
    var cellTemplateName by remember { mutableStateOf("CustomCell") }

    var uiVersion by remember { mutableStateOf(0) }

    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(Color(0xFF0E1118))
            .padding(10.dp)
    ) {
        Column(modifier = Modifier.fillMaxSize(), verticalArrangement = Arrangement.spacedBy(6.dp)) {
            // Верхняя панель
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(8.dp),
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text("Конструктор существа", color = Color.Cyan, fontSize = 15.sp)
                OutlinedTextField(
                    value = orgName,
                    onValueChange = { orgName = it },
                    modifier = Modifier.weight(1f).height(46.dp),
                    singleLine = true
                )
                Button(
                    onClick = {
                        if (cells.isNotEmpty()) {
                            val cx = cells.map { it.x }.average().toFloat()
                            val cy = cells.map { it.y }.average().toFloat()
                            val cellProps = FloatArray(cells.size * 13)
                            cells.forEachIndexed { i, c ->
                                val off = i * 13
                                cellProps[off + 0] = (c.x - cx) * 0.5f
                                cellProps[off + 1] = -(c.y - cy) * 0.5f
                                cellProps[off + 2] = c.radius
                                cellProps[off + 3] = c.hardness
                                cellProps[off + 4] = c.photoRatio
                                cellProps[off + 5] = c.toxinLevel
                                cellProps[off + 6] = c.mutationMod
                                cellProps[off + 7] = c.divisionAngle
                                cellProps[off + 8] = if (c.detachChild) 1.0f else 0.0f
                                cellProps[off + 9] = c.r
                                cellProps[off + 10] = c.g
                                cellProps[off + 11] = c.b
                                cellProps[off + 12] = c.spec.toFloat()
                            }
                            val boneProps = IntArray(bones.size * 3)
                            bones.forEachIndexed { i, b ->
                                boneProps[i * 3 + 0] = b.idxA
                                boneProps[i * 3 + 1] = b.idxB
                                boneProps[i * 3 + 2] = b.type
                            }
                            NativeBridge.registerCustomOrganism(orgName, cellProps, cells.size, boneProps, bones.size)
                            onSaved()
                        }
                    },
                    enabled = cells.isNotEmpty()
                ) {
                    Text("Сохранить", fontSize = 11.sp)
                }
                TextButton(onClick = onClose) {
                    Text("✕", color = Color.Red, fontSize = 15.sp)
                }
            }

            // Инструменты и Undo/Redo
            Row(
                modifier = Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()),
                horizontalArrangement = Arrangement.spacedBy(6.dp),
                verticalAlignment = Alignment.CenterVertically
            ) {
                listOf(0 to "+ Клетка", 1 to "Связь", 2 to "Настройка", 3 to "Удалить", 4 to "Передвинуть").forEach { (id, lbl) ->
                    Button(
                        onClick = { editorTool = id; linkSourceIdx = -1 },
                        colors = ButtonDefaults.buttonColors(
                            containerColor = if (editorTool == id) MaterialTheme.colorScheme.primary else Color(0xFF242B3D)
                        ),
                        contentPadding = PaddingValues(horizontal = 8.dp, vertical = 2.dp),
                        modifier = Modifier.height(30.dp)
                    ) {
                        Text(lbl, fontSize = 11.sp)
                    }
                }
                Button(
                    onClick = { bondType = if (bondType == 0) 1 else 0 },
                    colors = ButtonDefaults.buttonColors(containerColor = Color(0xFF3B3550)),
                    contentPadding = PaddingValues(horizontal = 8.dp, vertical = 2.dp),
                    modifier = Modifier.height(30.dp)
                ) {
                    Text(if (bondType == 0) "Кость" else "Мышца", fontSize = 11.sp)
                }
                Button(
                    onClick = {
                        if (undoStack.isNotEmpty()) {
                            redoStack.add(cells.map { it.copy() } to bones.map { it.copy() })
                            val prev = undoStack.removeAt(undoStack.size - 1)
                            cells.clear(); cells.addAll(prev.first)
                            bones.clear(); bones.addAll(prev.second)
                            uiVersion++
                        }
                    },
                    enabled = undoStack.isNotEmpty(),
                    contentPadding = PaddingValues(horizontal = 8.dp, vertical = 2.dp),
                    modifier = Modifier.height(30.dp)
                ) {
                    Text("↺ Отмена", fontSize = 11.sp)
                }
                Button(
                    onClick = {
                        if (redoStack.isNotEmpty()) {
                            undoStack.add(cells.map { it.copy() } to bones.map { it.copy() })
                            val next = redoStack.removeAt(redoStack.size - 1)
                            cells.clear(); cells.addAll(next.first)
                            bones.clear(); bones.addAll(next.second)
                            uiVersion++
                        }
                    },
                    enabled = redoStack.isNotEmpty(),
                    contentPadding = PaddingValues(horizontal = 8.dp, vertical = 2.dp),
                    modifier = Modifier.height(30.dp)
                ) {
                    Text("↻ Повтор", fontSize = 11.sp)
                }
            }

            // Палитра клеток
            Row(
                modifier = Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()),
                horizontalArrangement = Arrangement.spacedBy(6.dp),
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text("Клетки:", color = Color.Gray, fontSize = 11.sp)
                builtInTemplates.forEach { tpl ->
                    val isSel = (activeTemplate == tpl)
                    Row(
                        verticalAlignment = Alignment.CenterVertically,
                        modifier = Modifier
                            .background(if (isSel) Color(0xFF324A6D) else Color(0xFF1B202C), RoundedCornerShape(6.dp))
                            .border(1.dp, Color(tpl.r, tpl.g, tpl.b), RoundedCornerShape(6.dp))
                            .clickable { activeTemplate = tpl; editorTool = 0 }
                            .padding(horizontal = 8.dp, vertical = 4.dp)
                    ) {
                        Text(tpl.name, color = Color.White, fontSize = 11.sp)
                    }
                }
                customTemplates.forEachIndexed { idx, tpl ->
                    val isSel = (activeTemplate == tpl)
                    Row(
                        verticalAlignment = Alignment.CenterVertically,
                        modifier = Modifier
                            .background(if (isSel) Color(0xFF324A6D) else Color(0xFF1B202C), RoundedCornerShape(6.dp))
                            .border(1.dp, Color(tpl.r, tpl.g, tpl.b), RoundedCornerShape(6.dp))
                            .clickable { activeTemplate = tpl; editorTool = 0 }
                            .padding(horizontal = 6.dp, vertical = 4.dp)
                    ) {
                        Text(tpl.name, color = Color.Yellow, fontSize = 11.sp)
                        Spacer(Modifier.width(4.dp))
                        Text(
                            "✕",
                            color = Color.Red,
                            fontSize = 11.sp,
                            modifier = Modifier.clickable {
                                customTemplates = customTemplates.toMutableList().apply { removeAt(idx) }
                                saveCellTemplates(context, customTemplates)
                            }
                        )
                    }
                }
            }

            // Рабочая область
            Row(modifier = Modifier.weight(1f).fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                Box(
                    modifier = Modifier
                        .weight(1f)
                        .fillMaxHeight()
                        .background(Color(0xFF080A10), RoundedCornerShape(8.dp))
                        .border(1.dp, Color.DarkGray, RoundedCornerShape(8.dp))
                ) {
                    val v = uiVersion
                    Box(
                        modifier = Modifier
                            .fillMaxSize()
                            .pointerInput(editorTool, bondType, activeTemplate) {
                                detectTapGestures { offset ->
                                    val hitIdx = cells.indexOfFirst {
                                        hypot(it.x - offset.x, it.y - offset.y) <= it.radius * 2.2f
                                    }

                                    when (editorTool) {
                                        0 -> { // Добавить клетку
                                            if (hitIdx == -1) {
                                                recordHistory()
                                                cells.add(
                                                    EditorCell(
                                                        id = nextCellId++,
                                                        x = offset.x,
                                                        y = offset.y,
                                                        spec = activeTemplate.spec,
                                                        radius = activeTemplate.radius,
                                                        hardness = activeTemplate.hardness,
                                                        photoRatio = activeTemplate.photoRatio,
                                                        toxinLevel = activeTemplate.toxinLevel,
                                                        mutationMod = activeTemplate.mutationMod,
                                                        divisionAngle = activeTemplate.divisionAngle,
                                                        detachChild = activeTemplate.detachChild,
                                                        r = activeTemplate.r,
                                                        g = activeTemplate.g,
                                                        b = activeTemplate.b
                                                    )
                                                )
                                                selectedCellIdx = cells.lastIndex
                                            }
                                        }
                                        1 -> { // Связать
                                            if (hitIdx != -1) {
                                                if (linkSourceIdx == -1) {
                                                    linkSourceIdx = hitIdx
                                                } else if (linkSourceIdx != hitIdx) {
                                                    recordHistory()
                                                    val existing = bones.indexOfFirst {
                                                        (it.idxA == linkSourceIdx && it.idxB == hitIdx) ||
                                                        (it.idxB == linkSourceIdx && it.idxA == hitIdx)
                                                    }
                                                    if (existing != -1) {
                                                        bones.removeAt(existing)
                                                    } else {
                                                        bones.add(EditorBone(linkSourceIdx, hitIdx, bondType))
                                                    }
                                                    linkSourceIdx = -1
                                                } else {
                                                    linkSourceIdx = -1
                                                }
                                            }
                                        }
                                        2 -> { // Настройка
                                            selectedCellIdx = hitIdx
                                        }
                                        3 -> { // Удалить
                                            if (hitIdx != -1) {
                                                recordHistory()
                                                bones.removeAll { it.idxA == hitIdx || it.idxB == hitIdx }
                                                for (i in bones.indices) {
                                                    val b = bones[i]
                                                    bones[i] = b.copy(
                                                        idxA = if (b.idxA > hitIdx) b.idxA - 1 else b.idxA,
                                                        idxB = if (b.idxB > hitIdx) b.idxB - 1 else b.idxB
                                                    )
                                                }
                                                cells.removeAt(hitIdx)
                                                if (selectedCellIdx == hitIdx) selectedCellIdx = -1
                                                else if (selectedCellIdx > hitIdx) selectedCellIdx--
                                                if (linkSourceIdx == hitIdx) linkSourceIdx = -1
                                                else if (linkSourceIdx > hitIdx) linkSourceIdx--
                                            }
                                        }
                                    }
                                    uiVersion++
                                }
                            }
                    ) {
                        Canvas(modifier = Modifier.fillMaxSize()) {
                            @Suppress("UNUSED_EXPRESSION") v
                            bones.forEach { b ->
                                if (b.idxA in cells.indices && b.idxB in cells.indices) {
                                    val cA = cells[b.idxA]
                                    val cB = cells[b.idxB]
                                    drawLine(
                                        color = if (b.type == 0) Color(0xFF99EEFF) else Color(0xFFFF9944),
                                        start = Offset(cA.x, cA.y),
                                        end = Offset(cB.x, cB.y),
                                        strokeWidth = 5f
                                    )
                                }
                            }

                            cells.forEachIndexed { idx, c ->
                                val drawR = c.radius * 2.0f
                                drawCircle(
                                    color = Color(c.r, c.g, c.b),
                                    radius = drawR,
                                    center = Offset(c.x, c.y)
                                )
                                // Отрисовка направления деления (стрелочка)
                                val arrowX = c.x + cos(c.divisionAngle) * (drawR + 6f)
                                val arrowY = c.y + sin(c.divisionAngle) * (drawR + 6f)
                                drawLine(Color.Yellow, Offset(c.x, c.y), Offset(arrowX, arrowY), strokeWidth = 2.5f)

                                if (idx == selectedCellIdx || idx == linkSourceIdx) {
                                    drawCircle(
                                        color = if (idx == linkSourceIdx) Color.Cyan else Color.Yellow,
                                        radius = drawR + 4f,
                                        center = Offset(c.x, c.y),
                                        style = Stroke(width = 3f)
                                    )
                                }
                            }
                        }
                    }
                }

                // Панель настройки выбранной клетки
                if (selectedCellIdx in cells.indices) {
                    val cell = cells[selectedCellIdx]
                    Column(
                        modifier = Modifier
                            .width(225.dp)
                            .fillMaxHeight()
                            .background(Color(0xFF171B26), RoundedCornerShape(8.dp))
                            .padding(8.dp)
                            .verticalScroll(rememberScrollState()),
                        verticalArrangement = Arrangement.spacedBy(4.dp)
                    ) {
                        Text("Клетка #${cell.id}", color = Color.Yellow, fontSize = 13.sp)
                        Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                            listOf(0 to "Мет", 1 to "Жг", 2 to "Сен", 3 to "Хищ").forEach { (sp, nm) ->
                                Button(
                                    onClick = {
                                        recordHistory()
                                        cell.spec = sp
                                        when (sp) {
                                            1 -> { cell.r = 0.85f; cell.g = 0.80f; cell.b = 0.25f; cell.photoRatio = 0.1f }
                                            2 -> { cell.r = 0.35f; cell.g = 0.75f; cell.b = 0.95f; cell.photoRatio = 0.2f }
                                            3 -> { cell.r = 0.95f; cell.g = 0.22f; cell.b = 0.28f; cell.photoRatio = 0.05f }
                                            else -> {
                                                cell.photoRatio = 1.0f - cell.hardness
                                                cell.r = 0.2f + cell.hardness * 0.6f
                                                cell.g = 0.2f + cell.photoRatio * 0.75f
                                                cell.b = 0.3f + cell.hardness * 0.3f
                                            }
                                        }
                                        uiVersion++
                                    },
                                    contentPadding = PaddingValues(2.dp),
                                    modifier = Modifier.weight(1f).height(26.dp),
                                    colors = ButtonDefaults.buttonColors(
                                        containerColor = if (cell.spec == sp) MaterialTheme.colorScheme.primary else Color.DarkGray
                                    )
                                ) {
                                    Text(nm, fontSize = 10.sp)
                                }
                            }
                        }

                        Text("Радиус: ${cell.radius.toInt()}", color = Color.LightGray, fontSize = 11.sp)
                        Slider(value = cell.radius, onValueChange = { cell.radius = it; uiVersion++ }, valueRange = 8f..26f)

                        Text("Защита: ${(cell.hardness * 100).toInt()}%", color = Color.LightGray, fontSize = 11.sp)
                        Slider(value = cell.hardness, onValueChange = {
                            cell.hardness = it
                            if (cell.spec == 0) {
                                cell.photoRatio = 1.0f - it
                                cell.r = 0.2f + it * 0.6f
                                cell.g = 0.2f + cell.photoRatio * 0.75f
                                cell.b = 0.3f + it * 0.3f
                            }
                            uiVersion++
                        }, valueRange = 0.05f..0.95f)

                        Text("Токсин: ${(cell.toxinLevel * 100).toInt()}%", color = Color.LightGray, fontSize = 11.sp)
                        Slider(value = cell.toxinLevel, onValueChange = { cell.toxinLevel = it; uiVersion++ }, valueRange = 0f..1f)

                        Text("Мутаб.: ${(cell.mutationMod * 100).toInt()}%", color = Color.Magenta, fontSize = 11.sp)
                        Slider(value = cell.mutationMod, onValueChange = { cell.mutationMod = it; uiVersion++ }, valueRange = -0.5f..0.5f)

                        Text("Угол деления: ${(cell.divisionAngle * (180f / Math.PI)).toInt()}°", color = Color.Cyan, fontSize = 11.sp)
                        Slider(value = cell.divisionAngle, onValueChange = { cell.divisionAngle = it; uiVersion++ }, valueRange = -3.1416f..3.1416f)

                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Checkbox(checked = cell.detachChild, onCheckedChange = { cell.detachChild = it; uiVersion++ })
                            Text("Отпочковывать", color = Color.White, fontSize = 11.sp)
                        }

                        Button(
                            onClick = {
                                cellTemplateName = "Cell_${customTemplates.size + 1}"
                                showSaveCellDialog = true
                            },
                            colors = ButtonDefaults.buttonColors(containerColor = Color(0xFF335577)),
                            modifier = Modifier.fillMaxWidth()
                        ) {
                            Text("Сохранить шаблон", fontSize = 11.sp)
                        }
                    }
                }
            }
        }
    }

    if (showSaveCellDialog && selectedCellIdx in cells.indices) {
        val c = cells[selectedCellIdx]
        AlertDialog(
            onDismissRequest = { showSaveCellDialog = false },
            title = { Text("Сохранить шаблон клетки") },
            text = {
                OutlinedTextField(
                    value = cellTemplateName,
                    onValueChange = { cellTemplateName = it },
                    label = { Text("Название клетки") }
                )
            },
            confirmButton = {
                Button(onClick = {
                    val tpl = CellTemplate(
                        cellTemplateName.ifBlank { "CustomCell" },
                        c.spec, c.radius, c.hardness, c.photoRatio, c.toxinLevel,
                        c.mutationMod, c.divisionAngle, c.detachChild, c.r, c.g, c.b
                    )
                    customTemplates = customTemplates + tpl
                    saveCellTemplates(context, customTemplates)
                    activeTemplate = tpl
                    showSaveCellDialog = false
                }) {
                    Text("Сохранить")
                }
            },
            dismissButton = {
                TextButton(onClick = { showSaveCellDialog = false }) { Text("Отмена") }
            }
        )
    }
}
