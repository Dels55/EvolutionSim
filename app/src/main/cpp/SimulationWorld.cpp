#include "SimulationWorld.hpp"

SimulationWorld::SimulationWorld() {}

void SimulationWorld::init(const WorldConfig& cfg) {
    m_config = cfg;
    int32_t c = (int)(cfg.worldWidth/cfg.gridCellSize);
    int32_t r = (int)(cfg.worldHeight/cfg.gridCellSize);
    m_grid.resize(c > 0 ? c : 1, r > 0 ? r : 1, cfg.gridCellSize);
    m_activeCellCount = 0; m_activeBoneCount = 0;
    for(int i=0; i<MAX_CELLS; i++) m_cells[i].active = false;
    for(int i=0; i<MAX_BONES; i++) m_bones[i].active = false;
    
    // Тестовые объекты
    int32_t id1 = spawnCell(1400.0f, 1000.0f, 16.0f, 0.9f, 0.2f, 0.7f, 0.9f, 1);
    int32_t id2 = spawnCell(1430.0f, 1000.0f, 16.0f, 0.9f, 0.2f, 0.7f, 0.9f, 1);
    spawnBone(id1, id2, BoneType::HARD, 1.0f);
}

int32_t SimulationWorld::spawnCell(float x, float y, float r, float h, float vr, float vg, float vb, int32_t oid) {
    for(int i=0; i<MAX_CELLS; i++) {
        if(!m_cells[i].active) {
            Cell& c = m_cells[i];
            c.active = true; c.id = i; c.organismId = oid;
            c.posX = c.prevX = x; c.posY = c.prevY = y;
            c.radius = r; c.hardness = h; c.r = vr; c.g = vg; c.b = vb;
            c.mass = r * 0.1f; c.invMass = 1.0f/c.mass;
            m_activeCellCount++; return i;
        }
    }
    return -1;
}

int32_t SimulationWorld::spawnBone(int32_t a, int32_t b, BoneType t, float s) {
    for(int i=0; i<MAX_BONES; i++) {
        if(!m_bones[i].active) {
            BoneConstraint& bc = m_bones[i];
            bc.active = true; bc.cellA = a; bc.cellB = b; bc.type = t; bc.stiffness = s;
            float dx = m_cells[a].posX - m_cells[b].posX, dy = m_cells[a].posY - m_cells[b].posY;
            bc.restDistance = std::sqrt(dx*dx + dy*dy);
            m_activeBoneCount++; return i;
        }
    }
    return -1;
}

void SimulationWorld::destroyCell(int i) {
    if(!m_cells[i].active) return;
    m_cells[i].active = false; m_activeCellCount--;
    for(int j=0; j<MAX_BONES; j++) if(m_bones[j].cellA == i || m_bones[j].cellB == i) m_bones[j].active = false;
}

void SimulationWorld::update(float dt) {
    for(int i=0; i<MAX_CELLS; i++) {
        if(!m_cells[i].active) continue;
        Cell& c = m_cells[i];
        float vx = (c.posX - c.prevX) * 0.98f, vy = (c.posY - c.prevY) * 0.98f;
        c.prevX = c.posX; c.prevY = c.posY;
        c.posX += vx; c.posY += vy;
        c.amoebaPhase += dt * 2.0f;
        c.scaleX = 1.0f + 0.05f * std::sin(c.amoebaPhase);
        c.scaleY = 1.0f + 0.05f * std::cos(c.amoebaPhase);
    }
    // Простейшая коллизия для теста
    for(int i=0; i<MAX_CELLS; i++) {
        if(!m_cells[i].active) continue;
        for(int j=i+1; j<MAX_CELLS; j++) {
            if(!m_cells[j].active) continue;
            float dx = m_cells[j].posX-m_cells[i].posX, dy = m_cells[j].posY-m_cells[i].posY;
            float r = m_cells[i].radius + m_cells[j].radius;
            if(dx*dx + dy*dy < r*r) {
                float d = std::sqrt(dx*dx+dy*dy), o = (r-d)/d*0.5f;
                m_cells[i].posX -= dx*o; m_cells[i].posY -= dy*o;
                m_cells[j].posX += dx*o; m_cells[j].posY += dy*o;
            }
        }
    }
}
