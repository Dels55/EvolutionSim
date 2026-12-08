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
    float posX, posY, prevX, prevY;
    float radius = 12.0f, mass = 1.0f, invMass = 1.0f, hardness = 0.2f;
    float r, g, b, a = 1.0f;
    float amoebaPhase = 0.0f, scaleX = 1.0f, scaleY = 1.0f;
    float organics = 10.0f;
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
};

struct SubstanceGrid {
    int32_t cols, rows;
    float cellSize;
    std::vector<float> organics;
    void resize(int32_t c, int32_t r, float s) {
        cols = c; rows = r; cellSize = s;
        organics.assign((size_t)c * r, 0.1f);
    }
    inline int32_t idx(float x, float y) const {
        int cx = std::clamp((int)(x / cellSize), 0, cols - 1);
        int cy = std::clamp((int)(y / cellSize), 0, rows - 1);
        return cy * cols + cx;
    }
};

class SimulationWorld {
public:
    SimulationWorld();
    void init(const WorldConfig& config);
    void update(float dt);
    const Cell* getCells() const { return m_cells; }
    int32_t spawnCell(float x, float y, float r, float h, float vr, float vg, float vb, int32_t oid);
    void destroyCell(int32_t idx);
private:
    WorldConfig m_config;
    SubstanceGrid m_grid;
    Cell m_cells[MAX_CELLS];
    BoneConstraint m_bones[MAX_BONES];
};
