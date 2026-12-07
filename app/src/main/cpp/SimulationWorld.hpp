#pragma once
#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>

constexpr int32_t MAX_CELLS = 10000;
constexpr int32_t MAX_BONES = 20000;

enum class WorldMode : int32_t { PETRI_DISH = 0, TERRARIUM = 1 };
enum class BoneType : int32_t { HARD = 0, SOFT = 1 };

struct Cell {
    bool active = false;
    int32_t id = -1;
    int32_t organismId = -1;
    float posX, posY, prevX, prevY;
    float radius = 12.0f;
    float mass = 1.0f;
    float invMass = 1.0f;
    float hardness = 0.2f; // Влияет на урон и визуальный LOD
    float r = 0.2f, g = 0.8f, b = 0.4f, a = 1.0f;
    float amoebaPhase = 0.0f;
    float scaleX = 1.0f, scaleY = 1.0f;
};

struct BoneConstraint {
    bool active = false;
    int32_t cellA, cellB;
    float restDistance, stiffness;
    BoneType type;
};

struct WorldConfig {
    float worldWidth = 3000.0f;
    float worldHeight = 2000.0f;
    float gridCellSize = 25.0f;
    int32_t maxCellsPerOrganism = 64;
    int32_t numPheromones = 3;
    int32_t numProteins = 3;
    WorldMode mode = WorldMode::PETRI_DISH;
    float lightIntensity = 1.0f;
    float lightDiffusion = 0.35f;
    float lightAngleDeg = 270.0f;
};

struct SubstanceGrid {
    int32_t cols, rows;
    float cellSize;
    std::vector<float> organics; // Для отрисовки взвеси (частиц)
    void resize(int32_t c, int32_t r, float s) {
        cols = c; rows = r; cellSize = s;
        organics.assign((size_t)c * r, 0.1f);
    }
    inline int32_t idx(float x, float y) const {
        int cx = std::max(0, std::min(cols - 1, (int)(x / cellSize)));
        int cy = std::max(0, std::min(rows - 1, (int)(y / cellSize)));
        return cy * cols + cx;
    }
};

class SimulationWorld {
public:
    SimulationWorld();
    void init(const WorldConfig& config);
    void update(float dt);
    
    const Cell* getCells() const { return m_cells; }
    const BoneConstraint* getBones() const { return m_bones; }
    const SubstanceGrid& getGrid() const { return m_grid; }
    
    int32_t spawnCell(float x, float y, float r, float h, float vr, float vg, float vb, int32_t orgId);
    int32_t spawnBone(int32_t a, int32_t b, BoneType type, float stiffness);
    void destroyCell(int32_t idx);
    void spawnCollisionTest();

private:
    WorldConfig m_config;
    SubstanceGrid m_grid;
    Cell m_cells[MAX_CELLS];
    BoneConstraint m_bones[MAX_BONES];
    int32_t m_activeCells = 0;
    int32_t m_activeBones = 0;
};
