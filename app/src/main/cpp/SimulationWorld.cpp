#include "SimulationWorld.hpp"
#include <algorithm>

SimulationWorld::SimulationWorld() {}

void SimulationWorld::init(const WorldConfig& cfg) {
    m_config = cfg;
    m_grid.resize(cfg.worldWidth/cfg.gridCellSize, cfg.worldHeight/cfg.gridCellSize, cfg.gridCellSize);
    m_activeCellCount = 0; m_activeBoneCount = 0;
    for(int i=0; i<MAX_CELLS; i++) m_cells[i].active = false;
    for(int i=0; i<MAX_BONES; i++) m_bones[i].active = false;
    // Тестовый спавн
    int32_t c1 = spawnCell(1500, 1000, 15, 0.2, 0.2, 0.8, 0.3, 1);
    int32_t c2 = spawnCell(1530, 1000, 15, 0.2, 0.2, 0.8, 0.3, 1);
    spawnBone(c1, c2, BoneType::HARD, 1.0f);
}

int32_t SimulationWorld::spawnCell(float x, float y, float r, float h, float vr, float vg, float vb, int32_t oid) {
    if(m_activeCellCount >= MAX_CELLS) return -1;
    int i = m_activeCellCount++;
    Cell& c = m_cells[i];
    c.active = true; c.posX = c.prevX = x; c.posY = c.prevY = y;
    c.radius = r; c.hardness = h; c.r = vr; c.g = vg; c.b = vb; c.organismId = oid;
    return i;
}

int32_t SimulationWorld::spawnBone(int32_t a, int32_t b, BoneType t, float s) {
    if(m_activeBoneCount >= MAX_BONES) return -1;
    int i = m_activeBoneCount++;
    BoneConstraint& bc = m_bones[i];
    bc.active = true; bc.cellA = a; bc.cellB = b; bc.type = t; bc.stiffness = s;
    float dx = m_cells[a].posX - m_cells[b].posX, dy = m_cells[a].posY - m_cells[b].posY;
    bc.restDistance = sqrt(dx*dx + dy*dy);
    return i;
}

void SimulationWorld::update(float dt) {
    for(int i=0; i<m_activeCellCount; i++) {
        if(!m_cells[i].active) continue;
        Cell& c = m_cells[i];
        float vx = (c.posX - c.prevX) * 0.98f, vy = (c.posY - c.prevY) * 0.98f;
        c.prevX = c.posX; c.prevY = c.posY;
        c.posX += vx; c.posY += vy;
        c.amoebaPhase += dt * 3.0f;
        c.scaleX = 1.0f + 0.1f * sin(c.amoebaPhase);
        c.scaleY = 1.0f + 0.1f * cos(c.amoebaPhase);
    }
}
