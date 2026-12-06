#pragma once
#include <vector>
#include <cstdint>

enum class WorldMode : int32_t {
    PETRI_DISH = 0,
    TERRARIUM  = 1
};

struct WorldConfig {
    float worldWidth = 2000.0f;
    float worldHeight = 2000.0f;
    float gridCellSize = 20.0f;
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

    const WorldConfig& getConfig() const { return m_config; }
    const SubstanceGrid& getGrid() const { return m_grid; }
    uint64_t getCurrentTick() const { return m_tickCounter; }

private:
    WorldConfig m_config;
    SubstanceGrid m_grid;
    uint64_t m_tickCounter = 0;

    void updateSubstanceDiffusion(float dt);
};
