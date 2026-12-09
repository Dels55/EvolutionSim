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
    external fun setRenderSettings(qualityParticles: Int, qualityEffects: Int, qualityGlow: Int)
    external fun selectCellAt(x: Float, y: Float): Int
    external fun getSelectedCellDetails(): FloatArray?
    external fun clearSelection()
    external fun spawnCollisionTest()
    external fun triggerOutbreak()
    external fun saveOrganism(cellId: Int, name: String): Int
    external fun spawnSavedOrganism(idx: Int, x: Float, y: Float): Boolean
    external fun getSavedOrganismNames(): Array<String>
    external fun getEcosystemStats(): FloatArray
    external fun getTelemetry(): IntArray
    external fun onSurfaceCreated()
    external fun onSurfaceChanged(width: Int, height: Int)
    external fun drawFrame(visualMode: Boolean, zoom: Float, camX: Float, camY: Float)
}
