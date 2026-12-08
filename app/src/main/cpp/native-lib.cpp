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
    jint numPheromones, jint numProteins,
    jint mode, jboolean enableProkaryotes, jboolean enableViruses,
    jfloat lightIntensity, jfloat lightDiffusion, jfloat lightAngle
) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    WorldConfig config;
    config.worldWidth = width;
    config.worldHeight = height;
    config.gridCellSize = cellSize;
    config.maxCellsPerOrganism = maxCellsPerOrg;
    config.numPheromones = numPheromones;
    config.numProteins = numProteins;
    config.mode = static_cast<WorldMode>(mode);
    config.enableProkaryotes = enableProkaryotes;
    config.enableViruses = enableViruses;
    config.lightIntensity = lightIntensity;
    config.lightDiffusion = lightDiffusion;
    config.lightAngleDeg = lightAngle;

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
Java_com_evolution_sim_NativeBridge_setLightParams(
    JNIEnv* env, jobject /* this */,
    jfloat intensity, jfloat diffusion, jfloat angleDeg
) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (g_world) {
        g_world->setLightParams(intensity, diffusion, angleDeg);
    }
}

JNIEXPORT void JNICALL
Java_com_evolution_sim_NativeBridge_setRenderSettings(
    JNIEnv* env, jobject /* this */,
    jint qualityParticles, jint qualityEffects, jint qualityGlow
) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (!g_renderer) {
        g_renderer = std::make_unique<RendererGL>();
    }
    g_renderer->setQuality(qualityParticles, qualityEffects, qualityGlow);
}

JNIEXPORT void JNICALL
Java_com_evolution_sim_NativeBridge_spawnCollisionTest(JNIEnv* env, jobject /* this */) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (g_world) {
        g_world->spawnCollisionTest();
    }
}

JNIEXPORT jintArray JNICALL
Java_com_evolution_sim_NativeBridge_getTelemetry(JNIEnv* env, jobject /* this */) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    jint vals[3] = {0, 0, 0};
    if (g_world) {
        vals[0] = g_world->getActiveCellCount();
        vals[1] = g_world->getActiveBoneCount();
        vals[2] = static_cast<jint>(g_world->getCurrentTick() & 0x7FFFFFFF);
    }
    jintArray arr = env->NewIntArray(3);
    env->SetIntArrayRegion(arr, 0, 3, vals);
    return arr;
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
