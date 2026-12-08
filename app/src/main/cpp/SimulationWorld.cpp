#include "SimulationWorld.hpp"

SimulationWorld::SimulationWorld() {
    for(int i=0; i<MAX_CELLS; i++) m_cells[i].active = false;
    for(int i=0; i<MAX_BONES; i++) m_bones[i].active = false;
}

void SimulationWorld::init(const WorldConfig& config) {
    m_config = config;
    int c = std::max(1, (int)(config.worldWidth/config.gridCellSize));
    int r = std::max(1, (int)(config.worldHeight/config.gridCellSize));
    m_grid.resize(c, r, config.gridCellSize);
    for(int i=0; i<MAX_CELLS; i++) m_cells[i].active = false;
    
    // Начальный спавн
    spawnCell(config.worldWidth*0.5f, config.worldHeight*0.5f, 16.0f, 0.9f, 0.3f, 0.7f, 1.0f, 1);
    spawnCell(config.worldWidth*0.5f + 40.0f, config.worldHeight*0.5f, 16.0f, 0.1f, 1.0f, 0.4f, 0.3f, 2);
}

int32_t SimulationWorld::spawnCell(float x, float y, float r, float h, float vr, float vg, float vb, int32_t oid) {
    for(int i=0; i<MAX_CELLS; i++) {
        if(!m_cells[i].active) {
            Cell& c = m_cells[i];
            c.active = true; c.id = i; c.organismId = oid;
            c.posX = c.prevX = x; c.posY = c.prevY = y;
            c.radius = r; c.hardness = h; c.r = vr; c.g = vg; c.b = vb;
            c.invMass = 1.0f / (r * 0.2f);
            return i;
        }
    }
    return -1;
}

void SimulationWorld::destroyCell(int32_t idx) {
    if(idx >= 0 && idx < MAX_CELLS) {
        if(m_cells[idx].active) {
            m_grid.organics[m_grid.idx(m_cells[idx].posX, m_cells[idx].posY)] += 2.0f;
            m_cells[idx].active = false;
        }
    }
}

void SimulationWorld::update(float dt) {
    for(int i=0; i<MAX_CELLS; i++) {
        if(!m_cells[i].active) continue;
        Cell& c = m_cells[i];
        float vx = (c.posX - c.prevX) * 0.98f, vy = (c.posY - c.prevY) * 0.98f;
        c.prevX = c.posX; c.prevY = c.posY;
        c.posX += vx; c.posY += vy;
        c.amoebaPhase += dt * 2.5f;
        c.scaleX = 1.0f + 0.05f * std::sin(c.amoebaPhase);
        c.scaleY = 1.0f + 0.05f * std::cos(c.amoebaPhase);
    }
}
