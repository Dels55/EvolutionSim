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
    int32_t id = -1, organismId = -1;
    float posX, posY, prevX, prevY, velX, velY;
    float radius = 12.0f, mass = 1.0f, invMass = 1.0f, hardness = 0.2f;
    float organics = 10.0f, calcium = 1.0f, proteinMass = 2.0f;
    float r = 0.2f, g = 0.8f, b = 0.4f, a = 1.0f;
    float amoebaPhase = 0.0f, scaleX = 1.0f, scaleY = 1.0f;
};

struct BoneConstraint {
    bool active = false;
    int32_t cellA, cellB;
    float restDistance, stiffness;
    BoneType type;
};

struct WorldConfig {
    float worldWidth = 3000.0f, worldHeight = 2000.0f, gridCellSize = 25.0f;
    int32_t maxCellsPerOrganism = 64;
    WorldMode mode = WorldMode::PETRI_DISH;
    float lightIntensity = 1.0f, lightDiffusion = 0.35f, lightAngleDeg = 270.0f;
};

struct SubstanceGrid {
    int32_t cols, rows;
    float cellSize;
    std::vector<float> organics, calcium, light;
    void resize(int32_t c, int32_t r, float s) {
        cols = c; rows = r; cellSize = s;
        size_t total = (size_t)c * r;
        organics.assign(total, 0.1f); calcium.assign(total, 0.05f); light.assign(total, 1.0f);
    }
    inline int32_t idx(float x, float y) const {
        int cx = std::clamp((int)(x/cellSize), 0, cols-1);
        int cy = std::clamp((int)(y/cellSize), 0, rows-1);
        return cy * cols + cx;
    }
};

class SimulationWorld {
public:
    SimulationWorld();
    void init(const WorldConfig& cfg);
    void update(float dt);
    const Cell* getCells() const { return m_cells; }
    const BoneConstraint* getBones() const { return m_bones; }
    const SubstanceGrid& getGrid() const { return m_grid; }
    int32_t spawnCell(float x, float y, float r, float h, float vr, float vg, float vb, int32_t oid);
    int32_t spawnBone(int32_t a, int32_t b, BoneType t, float s);
    void destroyCell(int32_t idx);
    void spawnCollisionTest();
private:
    WorldConfig m_config;
    SubstanceGrid m_grid;
    Cell m_cells[MAX_CELLS];
    BoneConstraint m_bones[MAX_BONES];
    int32_t m_activeCellCount = 0, m_activeBoneCount = 0;
    void solvePhysics(float dt);
};
