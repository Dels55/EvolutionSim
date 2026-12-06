#include "SimulationWorld.hpp"

SimulationWorld::SimulationWorld() = default;
SimulationWorld::~SimulationWorld() = default;

void SimulationWorld::init(const WorldConfig& config) {
    m_config = config;
    int32_t cols = static_cast<int32_t>(m_config.worldWidth / m_config.gridCellSize);
    int32_t rows = static_cast<int32_t>(m_config.worldHeight / m_config.gridCellSize);
    if (cols < 1) cols = 1;
    if (rows < 1) rows = 1;
    m_grid.resize(cols, rows);
    m_tickCounter = 0;
}

void SimulationWorld::updateSubstanceDiffusion(float dt) {
    // Этап 3: здесь будет диффузия по плоской сетке
}

void SimulationWorld::update(float fixedDeltaTime) {
    updateSubstanceDiffusion(fixedDeltaTime);
    m_tickCounter++;
}
