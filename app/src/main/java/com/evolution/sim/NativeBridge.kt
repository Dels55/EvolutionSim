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
        mode: Int,
        enableProkaryotes: Boolean,
        enableViruses: Boolean
    )

    external fun stepSimulation(dt: Float)
    external fun onSurfaceCreated()
    external fun onSurfaceChanged(width: Int, height: Int)
    external fun drawFrame(visualMode: Boolean, zoom: Float, camX: Float, camY: Float)
}
