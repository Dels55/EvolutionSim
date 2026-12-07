#include <jni.h>
#include <memory>
#include "SimulationWorld.hpp"
#include "RendererGL.hpp"

static std::unique_ptr<SimulationWorld> g_world;
static std::unique_ptr<RendererGL> g_renderer;

extern "C" {
JNIEXPORT void JNICALL Java_com_evolution_sim_NativeBridge_initSimulation(
    JNIEnv* env, jobject thiz, jfloat width, jfloat height, jfloat cellSize, 
    jint maxCellsPerOrg, jint numPheromones, jint numProteins, 
    jint mode, jboolean enableProkaryotes, jboolean enableViruses, 
    jfloat lightIntensity, jfloat lightDiffusion, jfloat lightAngle
) {
    WorldConfig cfg; cfg.worldWidth=width; cfg.worldHeight=height; cfg.gridCellSize=cellSize;
    g_world = std::make_unique<SimulationWorld>(); g_world->init(cfg);
}

JNIEXPORT void JNICALL Java_com_evolution_sim_NativeBridge_stepSimulation(JNIEnv* env, jobject thiz, jfloat dt) {
    if(g_world) g_world->update(dt);
}

JNIEXPORT void JNICALL Java_com_evolution_sim_NativeBridge_onSurfaceCreated(JNIEnv* env, jobject thiz) {
    g_renderer = std::make_unique<RendererGL>(); g_renderer->onSurfaceCreated();
}

JNIEXPORT void JNICALL Java_com_evolution_sim_NativeBridge_onSurfaceChanged(JNIEnv* env, jobject thiz, jint w, jint h) {
    if(g_renderer) g_renderer->onSurfaceChanged(w,h);
}

JNIEXPORT void JNICALL Java_com_evolution_sim_NativeBridge_drawFrame(
    JNIEnv* env, jobject thiz, jboolean visualMode, jfloat zoom, jfloat camX, jfloat camY, jint qP, jint qB
) {
    if(g_renderer && g_world) g_renderer->render(*g_world, visualMode, zoom, camX, camY, qP, qB);
}
}
