#include <jni.h>
#include <memory>
#include "SimulationWorld.hpp"
#include "RendererGL.hpp"

static std::unique_ptr<SimulationWorld> g_world;
static std::unique_ptr<RendererGL> g_renderer;

extern "C" {
JNIEXPORT void JNICALL Java_com_evolution_sim_NativeBridge_initSimulation(JNIEnv* env, jobject th, jfloat w, jfloat h, jfloat cs, jint mc, jint mp, jint mpr, jint mo, jboolean ep, jboolean ev, jfloat li, jfloat ld, jfloat la) {
    WorldConfig cfg; cfg.worldWidth=w; cfg.worldHeight=h; cfg.gridCellSize=cs;
    g_world = std::make_unique<SimulationWorld>(); g_world->init(cfg);
}
JNIEXPORT void JNICALL Java_com_evolution_sim_NativeBridge_stepSimulation(JNIEnv* env, jobject th, jfloat dt) { if(g_world) g_world->update(dt); }
JNIEXPORT void JNICALL Java_com_evolution_sim_NativeBridge_onSurfaceCreated(JNIEnv* env, jobject th) { g_renderer = std::make_unique<RendererGL>(); g_renderer->onSurfaceCreated(); }
JNIEXPORT void JNICALL Java_com_evolution_sim_NativeBridge_onSurfaceChanged(JNIEnv* env, jobject th, jint w, jint h) { if(g_renderer) g_renderer->onSurfaceChanged(w,h); }
JNIEXPORT void JNICALL Java_com_evolution_sim_NativeBridge_drawFrame(JNIEnv* env, jobject th, jboolean v, jfloat z, jfloat x, jfloat y, jint p, jint b) {
    if(g_renderer && g_world) g_renderer->render(*g_world, v, z, x, y, p, b);
}
}
