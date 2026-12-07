#include <jni.h>
#include <memory>
#include <mutex>
#include "SimulationWorld.hpp"
#include "RendererGL.hpp"

static std::unique_ptr<SimulationWorld> g_world;
static std::unique_ptr<RendererGL> g_renderer;
static std::mutex g_simMutex;

extern "C" {

JNIEXPORT void JNICALL
Java_com_evolution_sim_NativeBridge_initSimulation(
    JNIEnv* env, jobject /* this */,
    jfloat width, jfloat height, jfloat cellSize, jint maxCellsPerOrg,
    jint mode, jboolean enableProkaryotes, jboolean enableViruses
) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    WorldConfig config;
    config.worldWidth = width;
    config.worldHeight = height;
    config.gridCellSize = cellSize;
    config.maxCellsPerOrganism = maxCellsPerOrg;
    config.mode = static_cast<WorldMode>(mode);
    config.enableProkaryotes = enableProkaryotes;
    config.enableViruses = enableViruses;

    g_world = std::make_unique<SimulationWorld>();
    g_world->init(config);

    if (!g_renderer) {
        g_renderer = std::make_unique<RendererGL>();
    }
}

JNIEXPORT void JNICALL
Java_com_evolution_sim_NativeBridge_stepSimulation(JNIEnv* env, jobject /* this */, jfloat dt) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (g_world) {
        g_world->update(dt);
    }
}

JNIEXPORT void JNICALL
Java_com_evolution_sim_NativeBridge_onSurfaceCreated(JNIEnv* env, jobject /* this */) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (!g_renderer) {
        g_renderer = std::make_unique<RendererGL>();
    }
    g_renderer->onSurfaceCreated();
}

JNIEXPORT void JNICALL
Java_com_evolution_sim_NativeBridge_onSurfaceChanged(JNIEnv* env, jobject /* this */, jint width, jint height) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (g_renderer) {
        g_renderer->onSurfaceChanged(width, height);
    }
}

JNIEXPORT void JNICALL
Java_com_evolution_sim_NativeBridge_drawFrame(
    JNIEnv* env, jobject /* this */,
    jboolean visualMode, jfloat zoom, jfloat camX, jfloat camY
) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (g_renderer && g_world) {
        g_renderer->render(*g_world, visualMode, zoom, camX, camY);
    }
}

}
