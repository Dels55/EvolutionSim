#pragma once
#include <vector>
#include <cstdint>
#include <cmath>

constexpr int32_t MAX_CELLS = 10000;
constexpr int32_t MAX_BONES = 20000;
constexpr int32_t SPATIAL_MAX_DIM = 200;
constexpr int32_t SPATIAL_BUCKETS = SPATIAL_MAX_DIM * SPATIAL_MAX_DIM;

enum class WorldMode : int32_t {
    PETRI_DISH = 0,
    TERRARIUM  = 1
};

enum class BoneType : int32_t {
    HARD = 0,
    SOFT = 1
};

struct Cell {
    bool active = false;
    int32_t id = -1;
    int32_t organismId = -1;

    float posX = 0.0f;
    float posY = 0.0f;
    float prevX = 0.0f;
    float prevY = 0.0f;
    float velX = 0.0f;
    float velY = 0.0f;

    float radius = 12.0f;
    float mass = 1.0f;
    float invMass = 1.0f;
    float hardness = 0.2f; // 0.0..1.0 (зависит от кальция и типа клетки)

    // Внутриклеточный состав
    float organics = 10.0f;
    float calcium = 1.0f;
    float sodium = 1.0f;
    float oxygen = 2.0f;
    float nitrogen = 2.0f;
    float proteinMass = 2.0f;

    // Визуальные свойства
    float r = 0.2f, g = 0.8f, b = 0.4f, a = 1.0f;
    float amoebaPhase = 0.0f;
    float scaleX = 1.0f;
    float scaleY = 1.0f;
};

struct BoneConstraint {
    bool active = false;
    int32_t cellA = -1;
    int32_t cellB = -1;
    float restDistance = 24.0f;
    float stiffness = 0.8f;
    BoneType type = BoneType::HARD;
};

struct WorldConfig {
    float worldWidth = 3000.0f;
    float worldHeight = 2000.0f;
    float gridCellSize = 25.0f;
    int32_t maxCellsPerOrganism = 64;
    int32_t numPheromones = 3;
    int32_t numProteins = 3;
    WorldMode mode = WorldMode::PETRI_DISH;
    bool enableProkaryotes = true;
    bool enableViruses = true;
    float gravityY = -9.81f;
    float magneticFieldAngle = 0.0f;

    // Глобальный свет
    float lightIntensity = 1.0f;
    float lightDiffusion = 0.35f;
    float lightAngleDeg = 270.0f;
};

struct SubstanceGrid {
    int32_t cols = 0;
    int32_t rows = 0;
    float cellSize = 25.0f;
    int32_t numPheromones = 3;
    int32_t numProteins = 3;

    // 5 базовых веществ
    std::vector<float> organics;
    std::vector<float> calcium;
    std::vector<float> sodium;
    std::vector<float> oxygen;
    std::vector<float> nitrogen;

    // Динамические каналы (num * cols * rows)
    std::vector<float> pheromones;
    std::vector<float> proteins;

    // Поле освещенности (0..2)
    std::vector<float> light;

    // Буфер-черновик для диффузии без аллокаций
    std::vector<float> tempBuffer;

    void resize(int32_t c, int32_t r, float size, int32_t pherCount, int32_t protCount) {
        cols = c;
        rows = r;
        cellSize = size;
        numPheromones = pherCount;
        numProteins = protCount;
        size_t total = static_cast<size_t>(c) * r;

        organics.assign(total, 0.2f);
        calcium.assign(total, 0.1f);
        sodium.assign(total, 0.1f);
        oxygen.assign(total, 0.8f);
        nitrogen.assign(total, 0.5f);

        pheromones.assign(total * pherCount, 0.0f);
        proteins.assign(total * protCount, 0.0f);
        light.assign(total, 1.0f);
        tempBuffer.assign(total, 0.0f);
    }

    inline int32_t idx(float worldX, float worldY) const {
        int32_t cx = static_cast<int32_t>(worldX / cellSize);
        int32_t cy = static_cast<int32_t>(worldY / cellSize);
        if (cx < 0) cx = 0;
        if (cx >= cols) cx = cols - 1;
        if (cy < 0) cy = 0;
        if (cy >= rows) cy = rows - 1;
        return cy * cols + cx;
    }
};

class SimulationWorld {
public:
    SimulationWorld();
    ~SimulationWorld();

    void init(const WorldConfig& config);
    void update(float fixedDeltaTime);
    void setLightParams(float intensity, float diffusion, float angleDeg);
    void spawnCollisionTest();

    const Cell* getCells() const { return m_cells; }
    int32_t getMaxUsedCellIndex() const { return m_highWaterCell; }
    int32_t getActiveCellCount() const { return m_activeCellCount; }

    const BoneConstraint* getBones() const { return m_bones; }
    int32_t getMaxUsedBoneIndex() const { return m_highWaterBone; }
    int32_t getActiveBoneCount() const { return m_activeBoneCount; }

    const WorldConfig& getConfig() const { return m_config; }
    const SubstanceGrid& getGrid() const { return m_grid; }
    uint64_t getCurrentTick() const { return m_tickCounter; }

    int32_t spawnCell(float x, float y, float radius, float hardness,
                      float vx, float vy, float r, float g, float b, int32_t orgId);
    int32_t spawnBone(int32_t cellA, int32_t cellB, BoneType type, float stiffness);
    void destroyCell(int32_t cellIdx);

private:
    WorldConfig m_config;
    SubstanceGrid m_grid;
    uint64_t m_tickCounter = 0;

    Cell m_cells[MAX_CELLS];
    int32_t m_freeCellStack[MAX_CELLS];
    int32_t m_freeCellTop = 0;
    int32_t m_highWaterCell = 0;
    int32_t m_activeCellCount = 0;

    BoneConstraint m_bones[MAX_BONES];
    int32_t m_freeBoneStack[MAX_BONES];
    int32_t m_freeBoneTop = 0;
    int32_t m_highWaterBone = 0;
    int32_t m_activeBoneCount = 0;

    // Spatial Hash Grid
    int32_t m_spatialHead[SPATIAL_BUCKETS];
    int32_t m_spatialNext[MAX_CELLS];
    int32_t m_spatialCols = 1;
    int32_t m_spatialRows = 1;
    float m_spatialCellSize = 40.0f;

    float m_lastDt = 1.0f / 60.0f;

    void updatePhysicsPBD(float dt);
    void solveConstraints();
    void buildSpatialGrid();
    void solveCollisions(float dt);
    void updateSubstancesAndLight(float dt);
    void diffuseField(float* data, float rate, float decay);
};
