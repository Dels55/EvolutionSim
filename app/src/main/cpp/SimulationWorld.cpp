#include "SimulationWorld.hpp"

SimulationWorld::SimulationWorld() {
    for(int i=0; i<MAX_CELLS; i++) m_cells[i].active = false;
    for(int i=0; i<MAX_BONES; i++) m_bones[i].active = false;
}

void SimulationWorld::init(const WorldConfig& config) {
    m_config = config;
    m_grid.resize((int)(config.worldWidth/config.gridCellSize), (int)(config.worldHeight/config.gridCellSize), config.gridCellSize);
    m_activeCells = 0; m_activeBones = 0;
    for(int i=0; i<MAX_CELLS; i++) m_cells[i].active = false;
    for(int i=0; i<MAX_BONES; i++) m_bones[i].active = false;
    spawnCollisionTest();
}

int32_t SimulationWorld::spawnCell(float x, float y, float r, float h, float vr, float vg, float vb, int32_t orgId) {
    for(int i=0; i<MAX_CELLS; i++) {
        if(!m_cells[i].active) {
            Cell& c = m_cells[i];
            c.active = true; c.id = i; c.organismId = orgId;
            c.posX = c.prevX = x; c.posY = c.prevY = y;
            c.radius = r; c.hardness = h; c.r = vr; c.g = vg; c.b = vb;
            c.mass = r * 0.15f; c.invMass = 1.0f / c.mass;
            m_activeCells++; return i;
        }
    }
    return -1;
}

int32_t SimulationWorld::spawnBone(int32_t a, int32_t b, BoneType type, float stiffness) {
    for(int i=0; i<MAX_BONES; i++) {
        if(!m_bones[i].active) {
            BoneConstraint& bc = m_bones[i];
            bc.active = true; bc.cellA = a; bc.cellB = b; bc.type = type; bc.stiffness = stiffness;
            float dx = m_cells[a].posX - m_cells[b].posX, dy = m_cells[a].posY - m_cells[b].posY;
            bc.restDistance = std::sqrt(dx*dx + dy*dy);
            m_activeBones++; return i;
        }
    }
    return -1;
}

void SimulationWorld::destroyCell(int32_t idx) {
    if(!m_cells[idx].active) return;
    int gIdx = m_grid.idx(m_cells[idx].posX, m_cells[idx].posY);
    m_grid.organics[gIdx] += 5.0f; // Выброс органики
    m_cells[idx].active = false; m_activeCells--;
    for(int i=0; i<MAX_BONES; i++) {
        if(m_bones[i].cellA == idx || m_bones[i].cellB == idx) m_bones[i].active = false;
    }
}

void SimulationWorld::spawnCollisionTest() {
    int32_t a = spawnCell(1300, 1000, 18, 0.95, 0.3, 0.7, 1.0, 10);
    int32_t b = spawnCell(1700, 1000, 18, 0.10, 1.0, 0.4, 0.3, 20);
    m_cells[a].prevX -= 8.0f; // Толкаем твердую клетку в мягкую
}

void SimulationWorld::update(float dt) {
    float damp = 0.98f;
    for(int i=0; i<MAX_CELLS; i++) {
        if(!m_cells[i].active) continue;
        Cell& c = m_cells[i];
        float vx = (c.posX - c.prevX) * damp, vy = (c.posY - c.prevY) * damp;
        c.prevX = c.posX; c.prevY = c.posY;
        c.posX += vx; c.posY += vy;
        c.amoebaPhase += dt * 3.0f;
        c.scaleX = 1.0f + 0.06f * std::sin(c.amoebaPhase);
        c.scaleY = 1.0f + 0.06f * std::cos(c.amoebaPhase);
        if(c.posX < c.radius) c.posX = c.radius;
        if(c.posX > m_config.worldWidth - c.radius) c.posX = m_config.worldWidth - c.radius;
    }
    // Коллизии и разрушение
    for(int i=0; i<MAX_CELLS; i++) {
        if(!m_cells[i].active) continue;
        for(int j=i+1; j<MAX_CELLS; j++) {
            if(!m_cells[j].active) continue;
            float dx = m_cells[j].posX - m_cells[i].posX, dy = m_cells[j].posY - m_cells[i].posY;
            float rSum = m_cells[i].radius + m_cells[j].radius;
            float d2 = dx*dx + dy*dy;
            if(d2 < rSum*rSum) {
                float d = std::sqrt(d2), overlap = (rSum - d) / d * 0.5f;
                m_cells[i].posX -= dx * overlap; m_cells[i].posY -= dy * overlap;
                m_cells[j].posX += dx * overlap; m_cells[j].posY += dy * overlap;
                
                float relV = std::abs((m_cells[i].posX - m_cells[i].prevX) - (m_cells[j].posX - m_cells[j].prevX));
                if(relV > 4.0f) {
                   if(m_cells[i].hardness > m_cells[j].hardness + 0.4f) destroyCell(j);
                   else if(m_cells[j].hardness > m_cells[i].hardness + 0.4f) destroyCell(i);
                }
            }
        }
    }
}
