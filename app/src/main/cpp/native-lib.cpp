#include <jni.h>
#include <memory>
#include "SimulationWorld.hpp"
#include "RendererGL.hpp"

static std::unique_ptr<SimulationWorld> world_ptr;
static std::unique_ptr<RendererGL> renderer_ptr;

extern "C" {
JNIEXPORT void JNICALL Java_com_evolution_sim_NativeBridge_initSimulation(JNIEnv* env, jobject thiz, jfloat w, jfloat h, jfloat cs, jint mc, jint mp, jint mpr, jint mo, jboolean ep, jboolean ev, jfloat li, jfloat ld, jfloat la) {
    WorldConfig cfg; cfg.worldWidth=w; cfg.worldHeight=h; cfg.gridCellSize=cs;
    world_ptr = std::make_unique<SimulationWorld>(); world_ptr->init(cfg);
}
JNIEXPORT void JNICALL Java_com_evolution_sim_NativeBridge_stepSimulation(JNIEnv* env, jobject thiz, jfloat dt) { if(world_ptr) world_ptr->update(dt); }
JNIEXPORT void JNICALL Java_com_evolution_sim_NativeBridge_onSurfaceCreated(JNIEnv* env, jobject thiz) { renderer_ptr = std::make_unique<RendererGL>(); renderer_ptr->onSurfaceCreated(); }
JNIEXPORT void JNICALL Java_com_evolution_sim_NativeBridge_onSurfaceChanged(JNIEnv* env, jobject thiz, jint w, jint h) { if(renderer_ptr) renderer_ptr->onSurfaceChanged(w,h); }
JNIEXPORT void JNICALL Java_com_evolution_sim_NativeBridge_drawFrame(JNIEnv* env, jobject thiz, jboolean v, jfloat z, jfloat x, jfloat y, jint p, jint b) {
    if(renderer_ptr && world_ptr) renderer_ptr->render(*world_ptr, v, z, x, y, p, b);
}
}
