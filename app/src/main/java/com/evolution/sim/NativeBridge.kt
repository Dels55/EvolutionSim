package com.evolution.sim
object NativeBridge {
    init { System.loadLibrary("evocore") }
    external fun initSimulation(w: Float, h: Float, cs: Float, mc: Int, mp: Int, mpr: Int, mode: Int, ep: Boolean, ev: Boolean, li: Float, ld: Float, la: Float)
    external fun stepSimulation(dt: Float)
    external fun onSurfaceCreated()
    external fun onSurfaceChanged(w: Int, h: Int)
    external fun drawFrame(vis: Boolean, zoom: Float, cx: Float, cy: Float, qP: Int, qB: Int)
}
