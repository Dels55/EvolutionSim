package com.evolution.sim

object NativeBridge {
    init {
        System.loadLibrary("evocore")
    }

    external fun initSimulation(
        width: Float,
        height: Float,
        cellSize: Float,
        maxCellsPerOrg: Int,
        numPheromones: Int,
        numProteins: Int,
        mode: Int,
        enableProkaryotes: Boolean,
        enableViruses: Boolean,
        lightIntensity: Float,
        lightDiffusion: Float,
        lightAngle: Float
    )

    external fun stepSimulation(dt: Float)
    external fun setLightParams(intensity: Float, diffusion: Float, angleDeg: Float)
    external fun setClimateParams(enabled: Boolean, minT: Float, maxT: Float, period: Float)
    external fun setRenderSettings(qualityParticles: Int, qualityEffects: Int, qualityGlow: Int)
    external fun applyBrush(
        toolId: Int, x: Float, y: Float, radius: Float, amount: Float,
        channelIdx: Int, mass: Float, radPower: Float, halfLife: Float
    )

    external fun selectCellAt(x: Float, y: Float): Int
    external fun getSelectedCellDetails(): FloatArray?
    external fun clearSelection()
    external fun spawnCollisionTest()
    external fun triggerOutbreak()
    external fun saveOrganism(cellId: Int, name: String): Int
    external fun registerCustomOrganism(
        name: String, cellProps: FloatArray, cellCount: Int, boneProps: IntArray, boneCount: Int
    ): Int
    external fun deleteSavedOrganism(idx: Int): Boolean
    external fun spawnSavedOrganism(idx: Int, x: Float, y: Float): Boolean
    external fun getSavedOrganismNames(): Array<String>
    external fun getSavedOrganismPreview(idx: Int): FloatArray?
    external fun saveWorldToFile(path: String): Boolean
    external fun loadWorldFromFile(path: String): Boolean
    external fun getWorldInfo(): FloatArray
    external fun getEcosystemStats(): FloatArray
    external fun getTelemetry(): IntArray
    external fun onSurfaceCreated()
    external fun onSurfaceChanged(width: Int, height: Int)
    external fun drawFrame(visualMode: Boolean, zoom: Float, camX: Float, camY: Float)
}
