#include "SimulationWorld.hpp"

SimulationWorld::SimulationWorld() {}

void SimulationWorld::init(const WorldConfig& cfg) {
    m_config = cfg;
    m_grid.resize((int)(cfg.worldWidth/cfg.gridCellSize), (int)(cfg.worldHeight/cfg.gridCellSize), cfg.gridCellSize);
    m_activeCellCount = 0; m_activeBoneCount = 0;
    for(int i=0; i<MAX_CELLS; i++) m_cells[i].active = false;
    for(int i=0; i<MAX_BONES; i++) m_bones[i].active = false;
    spawnCollisionTest();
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
            bc.restDistance = sqrt(dx*dx + dy*dy);
            m_activeBoneCount++; return i;
        }
    }
    return -1;
}

void SimulationWorld::destroyCell(int i) {
    if(!m_cells[i].active) return;
    int gIdx = m_grid.idx(m_cells[i].posX, m_cells[i].posY);
    m_grid.organics[gIdx] += m_cells[i].organics * 0.5f;
    m_cells[i].active = false; m_activeCellCount--;
    for(int j=0; j<MAX_BONES; j++) if(m_bones[j].cellA == i || m_bones[j].cellB == i) { m_bones[j].active = false; m_activeBoneCount--; }
}

void SimulationWorld::spawnCollisionTest() {
    int32_t c1 = spawnCell(1400, 1000, 15, 0.9, 0.3, 0.7, 0.9, 1);
    int32_t c2 = spawnCell(1600, 1000, 15, 0.1, 0.9, 0.3, 0.2, 2);
    m_cells[c1].prevX -= 5.0f; // Даем скорость для удара
}

void SimulationWorld::update(float dt) {
    if(dt < 0.001f) dt = 0.016f;
    // Интеграция Верле
    for(int i=0; i<MAX_CELLS; i++) {
        if(!m_cells[i].active) continue;
        Cell& c = m_cells[i];
        float vx = (c.posX - c.prevX) * 0.99f, vy = (c.posY - c.prevY) * 0.99f;
        c.prevX = c.posX; c.prevY = c.posY;
        c.posX += vx; c.posY += vy;
        c.amoebaPhase += dt * 3.0f;
        c.scaleX = 1.0f + 0.05f * sin(c.amoebaPhase);
        c.scaleY = 1.0f + 0.05f * cos(c.amoebaPhase);
        // Границы
        if(c.posX < c.radius) c.posX = c.radius; if(c.posX > m_config.worldWidth-c.radius) c.posX = m_config.worldWidth-c.radius;
        if(c.posY < c.radius) c.posY = c.radius; if(c.posY > m_config.worldHeight-c.radius) c.posY = m_config.worldHeight-c.radius;
    }
    // Связи и коллизии
    for(int iter=0; iter<3; iter++) {
        for(int i=0; i<MAX_BONES; i++) {
            if(!m_bones[i].active) continue;
            Cell &cA = m_cells[m_bones[i].cellA], &cB = m_cells[m_bones[i].cellB];
            float dx = cB.posX - cA.posX, dy = cB.posY - cA.posY, d = sqrt(dx*dx+dy*dy);
            float diff = (d - m_bones[i].restDistance) / d * m_bones[i].stiffness * 0.5f;
            cA.posX += dx * diff; cA.posY += dy * diff; cB.posX -= dx * diff; cB.posY -= dy * diff;
        }
        for(int i=0; i<MAX_CELLS; i++) {
            if(!m_cells[i].active) continue;
            for(int j=i+1; j<MAX_CELLS; j++) {
                if(!m_cells[j].active) continue;
                float dx = m_cells[j].posX-m_cells[i].posX, dy = m_cells[j].posY-m_cells[i].posY, d2 = dx*dx+dy*dy;
                float r = m_cells[i].radius + m_cells[j].radius;
                if(d2 < r*r) {
                    float d = sqrt(d2), overlap = (r-d)/d*0.5f;
                    m_cells[i].posX -= dx*overlap; m_cells[i].posY -= dy*overlap;
                    m_cells[j].posX += dx*overlap; m_cells[j].posY += dy*overlap;
                    // Разрушение при ударе
                    float relVx = (m_cells[i].posX-m_cells[i].prevX) - (m_cells[j].posX-m_cells[j].prevX);
                    if(abs(relVx) > 5.0f && m_cells[i].hardness > m_cells[j].hardness + 0.5f) destroyCell(j);
                }
            }
        }
    }
}
