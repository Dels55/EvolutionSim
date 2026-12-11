#include <jni.h>
#include <memory>
#include <mutex>
#include <vector>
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
Java_com_evolution_sim_NativeBridge_setClimateParams(
    JNIEnv* env, jobject /* this */,
    jboolean enabled, jfloat minT, jfloat maxT, jfloat period
) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (g_world) {
        g_world->setClimateParams(enabled, minT, maxT, period);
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
Java_com_evolution_sim_NativeBridge_applyBrush(
    JNIEnv* env, jobject /* this */,
    jint toolId, jfloat x, jfloat y, jfloat radius, jfloat amount,
    jint channelIdx, jfloat mass, jfloat radPower, jfloat halfLife
) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (g_world) {
        g_world->applyBrush(toolId, x, y, radius, amount, channelIdx, mass, radPower, halfLife);
    }
}

JNIEXPORT jint JNICALL
Java_com_evolution_sim_NativeBridge_selectCellAt(JNIEnv* env, jobject /* this */, jfloat x, jfloat y) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (g_world) {
        return g_world->selectCellAt(x, y);
    }
    return -1;
}

JNIEXPORT jfloatArray JNICALL
Java_com_evolution_sim_NativeBridge_getSelectedCellDetails(JNIEnv* env, jobject /* this */) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (!g_world) return nullptr;

    int id = g_world->getSelectedCellId();
    if (id < 0 || id >= g_world->getMaxUsedCellIndex()) return nullptr;

    const Cell* cells = g_world->getCells();
    const Cell& c = cells[id];
    if (!c.active) return nullptr;

    jfloat details[16];
    details[0] = static_cast<jfloat>(c.id);
    details[1] = static_cast<jfloat>(c.organismId);
    details[2] = static_cast<jfloat>(c.generation);
    details[3] = c.atp;
    details[4] = c.maxAtp;
    details[5] = c.age;
    details[6] = c.hardness;
    details[7] = c.photoRatio;
    details[8] = c.absorbRatio;
    details[9] = c.posX;
    details[10] = c.posY;
    details[11] = c.radius;
    details[12] = static_cast<jfloat>(static_cast<int32_t>(c.spec));
    details[13] = c.viralLoad;
    details[14] = c.toxinLevel;
    details[15] = c.mutationMod;

    jfloatArray res = env->NewFloatArray(16);
    env->SetFloatArrayRegion(res, 0, 16, details);
    return res;
}

JNIEXPORT void JNICALL
Java_com_evolution_sim_NativeBridge_clearSelection(JNIEnv* env, jobject /* this */) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (g_world) {
        g_world->setSelectedCellId(-1);
    }
}

JNIEXPORT void JNICALL
Java_com_evolution_sim_NativeBridge_spawnCollisionTest(JNIEnv* env, jobject /* this */) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (g_world) {
        g_world->spawnCollisionTest();
    }
}

JNIEXPORT void JNICALL
Java_com_evolution_sim_NativeBridge_triggerOutbreak(JNIEnv* env, jobject /* this */) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (g_world) {
        g_world->triggerOutbreak();
    }
}

JNIEXPORT jint JNICALL
Java_com_evolution_sim_NativeBridge_saveOrganism(JNIEnv* env, jobject /* this */, jint cellId, jstring name) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (!g_world) return -1;
    const char* nativeName = env->GetStringUTFChars(name, nullptr);
    int32_t idx = g_world->saveOrganismFromCell(cellId, nativeName);
    env->ReleaseStringUTFChars(name, nativeName);
    return idx;
}

JNIEXPORT jint JNICALL
Java_com_evolution_sim_NativeBridge_registerCustomOrganism(
    JNIEnv* env, jobject /* this */,
    jstring name, jfloatArray cellProps, jint cellCount, jintArray boneProps, jint boneCount
) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (!g_world) return -1;
    const char* nativeName = env->GetStringUTFChars(name, nullptr);
    jfloat* cPtr = env->GetFloatArrayElements(cellProps, nullptr);
    jint* bPtr = (boneCount > 0) ? env->GetIntArrayElements(boneProps, nullptr) : nullptr;

    int32_t res = g_world->registerCustomOrganism(nativeName, cPtr, cellCount, bPtr, boneCount);

    env->ReleaseFloatArrayElements(cellProps, cPtr, JNI_ABORT);
    if (bPtr) env->ReleaseIntArrayElements(boneProps, bPtr, JNI_ABORT);
    env->ReleaseStringUTFChars(name, nativeName);
    return res;
}

JNIEXPORT jboolean JNICALL
Java_com_evolution_sim_NativeBridge_deleteSavedOrganism(JNIEnv* env, jobject /* this */, jint idx) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (g_world) return g_world->deleteSavedOrganism(idx);
    return false;
}

JNIEXPORT jboolean JNICALL
Java_com_evolution_sim_NativeBridge_spawnSavedOrganism(JNIEnv* env, jobject /* this */, jint idx, jfloat x, jfloat y) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (g_world) {
        return g_world->spawnSavedOrganism(idx, x, y);
    }
    return false;
}

JNIEXPORT jobjectArray JNICALL
Java_com_evolution_sim_NativeBridge_getSavedOrganismNames(JNIEnv* env, jobject /* this */) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (!g_world) return env->NewObjectArray(0, env->FindClass("java/lang/String"), nullptr);

    const auto& orgs = g_world->getSavedOrganisms();
    jclass stringClass = env->FindClass("java/lang/String");
    jobjectArray arr = env->NewObjectArray(static_cast<jsize>(orgs.size()), stringClass, nullptr);

    for (size_t i = 0; i < orgs.size(); ++i) {
        jstring str = env->NewStringUTF(orgs[i].name.c_str());
        env->SetObjectArrayElement(arr, static_cast<jsize>(i), str);
        env->DeleteLocalRef(str);
    }
    return arr;
}

JNIEXPORT jfloatArray JNICALL
Java_com_evolution_sim_NativeBridge_getSavedOrganismPreview(JNIEnv* env, jobject /* this */, jint idx) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (!g_world) return nullptr;
    const auto& orgs = g_world->getSavedOrganisms();
    if (idx < 0 || idx >= static_cast<int32_t>(orgs.size())) return nullptr;

    const SavedOrganism& org = orgs[idx];
    std::vector<float> buf;
    buf.push_back(static_cast<float>(org.cells.size()));
    for (const auto& c : org.cells) {
        buf.push_back(c.relX);
        buf.push_back(c.relY);
        buf.push_back(c.radius);
        buf.push_back(c.r);
        buf.push_back(c.g);
        buf.push_back(c.b);
    }
    buf.push_back(static_cast<float>(org.bones.size()));
    for (const auto& b : org.bones) {
        buf.push_back(static_cast<float>(b.idxA));
        buf.push_back(static_cast<float>(b.idxB));
    }

    jfloatArray res = env->NewFloatArray(static_cast<jsize>(buf.size()));
    env->SetFloatArrayRegion(res, 0, static_cast<jsize>(buf.size()), buf.data());
    return res;
}

JNIEXPORT jboolean JNICALL
Java_com_evolution_sim_NativeBridge_saveWorldToFile(JNIEnv* env, jobject /* this */, jstring path) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    if (!g_world) return false;
    const char* p = env->GetStringUTFChars(path, nullptr);
    bool ok = g_world->saveToFile(p);
    env->ReleaseStringUTFChars(path, p);
    return ok;
}

JNIEXPORT jboolean JNICALL
Java_com_evolution_sim_NativeBridge_loadWorldFromFile(JNIEnv* env, jobject /* this */, jstring path) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    const char* p = env->GetStringUTFChars(path, nullptr);
    auto newWorld = std::make_unique<SimulationWorld>();
    bool ok = newWorld->loadFromFile(p);
    env->ReleaseStringUTFChars(path, p);
    if (ok) {
        g_world = std::move(newWorld);
        if (!g_renderer) {
            g_renderer = std::make_unique<RendererGL>();
        }
    }
    return ok;
}

JNIEXPORT jfloatArray JNICALL
Java_com_evolution_sim_NativeBridge_getWorldInfo(JNIEnv* env, jobject /* this */) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    jfloat info[5] = {3000.0f, 2000.0f, 1.0f, 0.35f, 270.0f};
    if (g_world) {
        const auto& cfg = g_world->getConfig();
        info[0] = cfg.worldWidth;
        info[1] = cfg.worldHeight;
        info[2] = cfg.lightIntensity;
        info[3] = cfg.lightDiffusion;
        info[4] = cfg.lightAngleDeg;
    }
    jfloatArray arr = env->NewFloatArray(5);
    env->SetFloatArrayRegion(arr, 0, 5, info);
    return arr;
}

JNIEXPORT jfloatArray JNICALL
Java_com_evolution_sim_NativeBridge_getEcosystemStats(JNIEnv* env, jobject /* this */) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    jfloat stats[6] = {0, 0, 0, 0, 0, 0};
    if (g_world) {
        int32_t meta, flag, sens, pred, maxGen;
        float avgAge;
        g_world->getEcosystemStats(meta, flag, sens, pred, avgAge, maxGen);
        stats[0] = static_cast<jfloat>(meta);
        stats[1] = static_cast<jfloat>(flag);
        stats[2] = static_cast<jfloat>(sens);
        stats[3] = static_cast<jfloat>(pred);
        stats[4] = avgAge;
        stats[5] = static_cast<jfloat>(maxGen);
    }
    jfloatArray arr = env->NewFloatArray(6);
    env->SetFloatArrayRegion(arr, 0, 6, stats);
    return arr;
}

JNIEXPORT jintArray JNICALL
Java_com_evolution_sim_NativeBridge_getTelemetry(JNIEnv* env, jobject /* this */) {
    std::lock_guard<std::mutex> lock(g_simMutex);
    jint vals[4] = {0, 0, 0, 0};
    if (g_world) {
        vals[0] = g_world->getActiveCellCount();
        vals[1] = g_world->getActiveBoneCount();
        vals[2] = static_cast<jint>(g_world->getCurrentTick() & 0x7FFFFFFF);
        vals[3] = g_world->getActiveVirusCount();
    }
    jintArray arr = env->NewIntArray(4);
    env->SetIntArrayRegion(arr, 0, 4, vals);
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
