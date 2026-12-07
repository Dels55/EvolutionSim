package com.evolution.sim
object NativeBridge {
    init { System.loadLibrary("evocore") }
    external fun initSimulation(w: Float, h: Float, cs: Float, mc: Int, mp: Int, mpr: Int, mo: Int, ep: Boolean, ev: Boolean, li: Float, ld: Float, la: Float)
    external fun stepSimulation(dt: Float)
    external fun onSurfaceCreated()
    external fun onSurfaceChanged(w: Int, h: Int)
    external fun drawFrame(v: Boolean, z: Float, x: Float, y: Float, p: Int, b: Int)
}
