#pragma once
#include <vector>
#include <cstdint>
#include <cmath>

constexpr int32_t MAX_CELLS = 10000;
constexpr int32_t MAX_BONES = 20000;
constexpr int32_t MAX_ORGANISMS = 1000;

enum class WorldMode : int32_t {
    PETRI_DISH = 0,
    TERRARIUM  = 1
};

enum class BoneType : int32_t {
    HARD = 0, // Твердая кость (жесткая фиксация дистанции)
    SOFT = 1  // Мягкая кость (пружинящая связь с эластичностью)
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
    float hardness = 0.5f; // Порог прочности (для разрушения и урона)
    
    // Визуальные/биологические свойства
    float r = 0.2f, g = 0.8f, b = 0.4f, a = 1.0f;
    float amoebaPhase = 0.0f; // Фаза амебоидного колебания мембраны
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
    WorldMode mode = WorldMode::PETRI_DISH;
    bool enableProkaryotes = true;
    bool enableViruses = true;
    float gravityY = -9.81f;
    float magneticFieldAngle = 0.0f;
};

struct SubstanceGrid {
    int32_t cols = 0;
    int32_t rows = 0;
    std::vector<float> foodConcentration;
    std::vector<float> mineralConcentration;
    std::vector<float> pheromoneAlpha;

    void resize(int32_t c, int32_t r) {
        cols = c;
        rows = r;
        foodConcentration.assign(c * r, 0.0f);
        mineralConcentration.assign(c * r, 0.0f);
        pheromoneAlpha.assign(c * r, 0.0f);
    }
};

class SimulationWorld {
public:
    SimulationWorld();
    ~SimulationWorld();

    void init(const WorldConfig& config);
    void update(float fixedDeltaTime);

    // Доступ к плоским буферам памяти
    const Cell* getCells() const { return m_cells; }
    int32_t getCellCount() const { return m_activeCellCount; }

    const BoneConstraint* getBones() const { return m_bones; }
    int32_t getBoneCount() const { return m_activeBoneCount; }

    const WorldConfig& getConfig() const { return m_config; }
    const SubstanceGrid& getGrid() const { return m_grid; }
    uint64_t getCurrentTick() const { return m_tickCounter; }

    int32_t spawnCell(float x, float y, float radius, float r, float g, float b, int32_t orgId);
    int32_t spawnBone(int32_t cellA, int32_t cellB, BoneType type, float stiffness);

private:
    WorldConfig m_config;
    SubstanceGrid m_grid;
    uint64_t m_tickCounter = 0;

    // Статический плоский пул частиц (Zero allocation в цикле)
    Cell m_cells[MAX_CELLS];
    int32_t m_activeCellCount = 0;

    BoneConstraint m_bones[MAX_BONES];
    int32_t m_activeBoneCount = 0;

    void updatePhysicsPBD(float dt);
    void solveConstraints();
    void solveCollisions();
    void spawnTestOrganisms();
};
