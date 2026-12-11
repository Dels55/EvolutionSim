#include "SimulationWorld.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <cstring>

SimulationWorld::SimulationWorld() = default;
SimulationWorld::~SimulationWorld() = default;

void SimulationWorld::init(const WorldConfig& config) {
    m_config = config;
    m_globalTime = 0.0f;

    float effectiveCellSize = m_config.gridCellSize;
    int32_t cols = std::max(1, static_cast<int32_t>(m_config.worldWidth / effectiveCellSize));
    int32_t rows = std::max(1, static_cast<int32_t>(m_config.worldHeight / effectiveCellSize));
    while (static_cast<int64_t>(cols) * rows > 120000) {
        effectiveCellSize *= 1.25f;
        cols = std::max(1, static_cast<int32_t>(m_config.worldWidth / effectiveCellSize));
        rows = std::max(1, static_cast<int32_t>(m_config.worldHeight / effectiveCellSize));
    }
    m_config.gridCellSize = effectiveCellSize;

    m_grid.resize(cols, rows, effectiveCellSize, m_config.numPheromones, m_config.numProteins);

    m_freeCellTop = 0;
    m_highWaterCell = 0;
    m_activeCellCount = 0;
    m_selectedCellId = -1;
    for (int i = 0; i < MAX_CELLS; ++i) m_cells[i].active = false;

    m_freeBoneTop = 0;
    m_highWaterBone = 0;
    m_activeBoneCount = 0;
    for (int i = 0; i < MAX_BONES; ++i) m_bones[i].active = false;

    for (int i = 0; i < MAX_VIRUSES; ++i) m_viruses[i].active = false;
    m_activeVirusCount = 0;

    for (int i = 0; i < MAX_STRUCTURES; ++i) m_structures[i].active = false;
    m_highWaterStruct = 0;

    m_spatialCellSize = 45.0f;
    m_spatialCols = std::clamp(static_cast<int32_t>(m_config.worldWidth / m_spatialCellSize) + 1, 1, SPATIAL_MAX_DIM);
    m_spatialRows = std::clamp(static_cast<int32_t>(m_config.worldHeight / m_spatialCellSize) + 1, 1, SPATIAL_MAX_DIM);

    m_tickCounter = 0;
    seedRandomPopulation(50);
    spawnCollisionTest();

    if (m_config.enableViruses) {
        std::uniform_real_distribution<float> dx(200.0f, m_config.worldWidth - 200.0f);
        std::uniform_real_distribution<float> dy(200.0f, m_config.worldHeight - 200.0f);
        float snip[4] = { 0.7f, -0.5f, 0.3f, -0.2f };
        for (int i = 0; i < 8; ++i) {
            spawnVirus(dx(m_rng), dy(m_rng), 6.0f * std::cos(i * 0.8f), 6.0f * std::sin(i * 0.8f), snip);
        }
    }
}

void SimulationWorld::setLightParams(float intensity, float diffusion, float angleDeg) {
    m_config.lightIntensity = intensity;
    m_config.lightDiffusion = diffusion;
    m_config.lightAngleDeg = angleDeg;
}

void SimulationWorld::setClimateParams(bool enabled, float minT, float maxT, float period) {
    m_config.enableClimateCycle = enabled;
    m_config.climateMinTemp = minT;
    m_config.climateMaxTemp = maxT;
    m_config.climatePeriodSec = std::max(5.0f, period);
}

void SimulationWorld::seedRandomPopulation(int count) {
    std::uniform_real_distribution<float> distX(200.0f, m_config.worldWidth - 200.0f);
    std::uniform_real_distribution<float> distY(200.0f, m_config.worldHeight - 200.0f);
    std::uniform_real_distribution<float> distTrait(0.05f, 0.95f);
    std::uniform_int_distribution<int> distSpec(0, 3);

    for (int i = 0; i < count; ++i) {
        float x = distX(m_rng);
        float y = distY(m_rng);
        float hard = distTrait(m_rng);
        CellSpecialization spec = static_cast<CellSpecialization>(distSpec(m_rng));

        float r = 0.2f, g = 0.8f, b = 0.4f;
        if (spec == CellSpecialization::FLAGELLUM) {
            r = 0.85f; g = 0.80f; b = 0.25f;
        } else if (spec == CellSpecialization::SENSOR) {
            r = 0.35f; g = 0.75f; b = 0.95f;
        } else if (spec == CellSpecialization::PREDATOR) {
            r = 0.95f; g = 0.22f; b = 0.28f;
        } else {
            float photo = 1.0f - hard;
            r = 0.2f + hard * 0.6f;
            g = 0.2f + photo * 0.75f;
            b = 0.3f + hard * 0.3f;
        }

        int32_t idx = spawnCell(x, y, 13.0f, hard, 0.0f, 0.0f, r, g, b, 100 + i, spec);
        if (idx != -1) {
            m_cells[idx].brain.initRandom(m_rng);
            m_cells[idx].toxinLevel = (spec == CellSpecialization::PREDATOR) ? 0.05f : (distTrait(m_rng) * 0.4f);
            std::uniform_real_distribution<float> modDist(-0.5f, 0.5f);
            m_cells[idx].mutationMod = modDist(m_rng);
        }
    }
}

int32_t SimulationWorld::selectCellAt(float x, float y) {
    int32_t bestId = -1;
    float minSq = 1200.0f;
    for (int i = 0; i < m_highWaterCell; ++i) {
        if (!m_cells[i].active) continue;
        float dx = m_cells[i].posX - x;
        float dy = m_cells[i].posY - y;
        float d2 = dx * dx + dy * dy;
        if (d2 < minSq) {
            minSq = d2;
            bestId = i;
        }
    }
    m_selectedCellId = bestId;
    return bestId;
}

int32_t SimulationWorld::spawnCell(float x, float y, float radius, float hardness,
                                   float vx, float vy, float r, float g, float b, int32_t orgId,
                                   CellSpecialization spec) {
    int32_t idx = -1;
    if (m_freeCellTop > 0) {
        idx = m_freeCellStack[--m_freeCellTop];
    } else if (m_highWaterCell < MAX_CELLS) {
        idx = m_highWaterCell++;
    } else {
        return -1;
    }

    Cell& c = m_cells[idx];
    c.active = true;
    c.id = idx;
    c.organismId = orgId;
    c.generation = 1;
    c.spec = spec;
    c.posX = x;
    c.posY = y;
    c.prevX = x - vx * m_lastDt;
    c.prevY = y - vy * m_lastDt;
    c.angle = static_cast<float>(idx * 13 % 360) * (3.14159265f / 180.0f);
    c.radius = radius;
    c.hardness = std::clamp(hardness, 0.05f, 0.95f);
    c.mass = radius * (0.1f + c.hardness * 0.25f);
    c.invMass = (c.mass > 0.0f) ? (1.0f / c.mass) : 0.0f;

    c.atp = 40.0f;
    c.maxAtp = 90.0f + c.radius * 2.0f;
    c.age = 0.0f;
    c.viralLoad = 0.0f;
    c.toxinLevel = 0.1f;
    c.mutationMod = 0.0f;
    c.divisionAngle = 0.0f;
    c.detachChild = true;

    if (c.spec == CellSpecialization::METABOLIC_ARMORED) {
        c.photoRatio = 1.0f - c.hardness;
        c.absorbRatio = 0.4f;
    } else if (c.spec == CellSpecialization::FLAGELLUM) {
        c.photoRatio = 0.1f;
        c.absorbRatio = 0.5f;
    } else if (c.spec == CellSpecialization::PREDATOR) {
        c.photoRatio = 0.05f;
        c.absorbRatio = 0.3f;
    } else {
        c.photoRatio = 0.2f;
        c.absorbRatio = 0.6f;
    }

    c.organics = 4.0f;
    c.calcium = 0.5f + c.hardness * 10.0f;
    c.sodium = 1.0f;
    c.oxygen = 1.5f;
    c.nitrogen = 1.5f;
    c.proteinMass = 2.0f;

    c.r = r; c.g = g; c.b = b; c.a = 1.0f;
    c.amoebaPhase = static_cast<float>(idx * 17 % 100) * 0.1f;
    c.scaleX = 1.0f;
    c.scaleY = 1.0f;
    c.brain.initRandom(m_rng);

    m_activeCellCount++;
    return idx;
}

int32_t SimulationWorld::spawnBone(int32_t cellA, int32_t cellB, BoneType type, float stiffness) {
    if (cellA < 0 || cellB < 0 || !m_cells[cellA].active || !m_cells[cellB].active) return -1;

    int32_t idx = -1;
    if (m_freeBoneTop > 0) {
        idx = m_freeBoneStack[--m_freeBoneTop];
    } else if (m_highWaterBone < MAX_BONES) {
        idx = m_highWaterBone++;
    } else {
        return -1;
    }

    BoneConstraint& b = m_bones[idx];
    b.active = true;
    b.cellA = cellA;
    b.cellB = cellB;
    b.type = type;
    b.stiffness = stiffness;

    float dx = m_cells[cellB].posX - m_cells[cellA].posX;
    float dy = m_cells[cellB].posY - m_cells[cellA].posY;
    b.restDistance = std::sqrt(dx * dx + dy * dy);

    m_activeBoneCount++;
    return idx;
}

int32_t SimulationWorld::getOrganismCellCount(int32_t orgId) const {
    int cnt = 0;
    for (int i = 0; i < m_highWaterCell; ++i) {
        if (m_cells[i].active && m_cells[i].organismId == orgId) cnt++;
    }
    return cnt;
}

void SimulationWorld::spawnVirus(float x, float y, float vx, float vy, const float* geneSnippet) {
    for (int i = 0; i < MAX_VIRUSES; ++i) {
        if (!m_viruses[i].active) {
            VirusParticle& v = m_viruses[i];
            v.active = true;
            v.posX = x;
            v.posY = y;
            v.velX = vx;
            v.velY = vy;
            v.life = 25.0f;
            for (int k = 0; k < 4; ++k) v.geneSnippet[k] = geneSnippet[k];
            m_activeVirusCount++;
            return;
        }
    }
}

void SimulationWorld::triggerOutbreak() {
    float cx = m_config.worldWidth * 0.5f;
    float cy = m_config.worldHeight * 0.5f;
    if (m_selectedCellId >= 0 && m_selectedCellId < m_highWaterCell && m_cells[m_selectedCellId].active) {
        cx = m_cells[m_selectedCellId].posX;
        cy = m_cells[m_selectedCellId].posY;
        m_cells[m_selectedCellId].viralLoad = 0.85f;
    }

    float snip[4] = { 0.8f, -0.6f, 0.4f, -0.2f };
    for (int i = 0; i < 20; ++i) {
        float ang = (i * 3.14159265f * 2.0f) / 20.0f;
        spawnVirus(cx, cy, std::cos(ang) * 28.0f, std::sin(ang) * 28.0f, snip);
    }
}

int32_t SimulationWorld::spawnStructure(StructureType type, float x, float y, float radius, float mass, float radPower, float halfLife) {
    if (x < 0.0f || x > m_config.worldWidth || y < 0.0f || y > m_config.worldHeight) return -1;

    for (int i = 0; i < m_highWaterStruct; ++i) {
        if (!m_structures[i].active) continue;
        float dx = m_structures[i].posX - x;
        float dy = m_structures[i].posY - y;
        float minDist = (m_structures[i].radius + radius) * 0.45f;
        if (dx * dx + dy * dy < minDist * minDist) return -1;
    }

    int32_t idx = -1;
    for (int i = 0; i < m_highWaterStruct; ++i) {
        if (!m_structures[i].active) { idx = i; break; }
    }
    if (idx == -1) {
        if (m_highWaterStruct < MAX_STRUCTURES) idx = m_highWaterStruct++;
        else return -1;
    }

    WorldStructure& s = m_structures[idx];
    s.active = true;
    s.type = type;
    s.posX = x;
    s.posY = y;
    s.prevX = x;
    s.prevY = y;
    s.radius = std::clamp(radius, 8.0f, 150.0f);
    s.mass = std::max(0.5f, mass);
    s.invMass = (type == StructureType::MOVABLE) ? (1.0f / s.mass) : 0.0f;
    s.radPower = std::clamp(radPower, 0.1f, 10.0f);
    s.halfLife = halfLife;
    s.age = 0.0f;
    return idx;
}

void SimulationWorld::applyBrush(int32_t toolId, float x, float y, float radius, float amount,
                                  int32_t channelIdx, float mass, float radPower, float halfLife) {
    BrushTool tool = static_cast<BrushTool>(toolId);
    if (tool == BrushTool::NONE) return;

    if (tool == BrushTool::WALL) {
        spawnStructure(StructureType::WALL, x, y, radius, 100.0f, 0.0f, 0.0f);
        return;
    }
    if (tool == BrushTool::MOVABLE_STRUCT) {
        spawnStructure(StructureType::MOVABLE, x, y, radius, mass, 0.0f, 0.0f);
        return;
    }
    if (tool == BrushTool::RADIOACTIVE) {
        spawnStructure(StructureType::RADIOACTIVE, x, y, radius, 10.0f, radPower, halfLife);
        return;
    }
    if (tool == BrushTool::STRUCTURE_ERASER) {
        float rSq = radius * radius;
        for (int i = 0; i < m_highWaterStruct; ++i) {
            if (!m_structures[i].active) continue;
            float dx = m_structures[i].posX - x;
            float dy = m_structures[i].posY - y;
            if (dx * dx + dy * dy <= rSq + m_structures[i].radius * m_structures[i].radius) {
                m_structures[i].active = false;
            }
        }
        return;
    }
    if (tool == BrushTool::CELL_ERASER) {
        float rSq = radius * radius;
        for (int i = 0; i < m_highWaterCell; ++i) {
            if (!m_cells[i].active) continue;
            float dx = m_cells[i].posX - x;
            float dy = m_cells[i].posY - y;
            if (dx * dx + dy * dy <= rSq) {
                destroyCell(i);
            }
        }
        for (int i = 0; i < MAX_VIRUSES; ++i) {
            if (!m_viruses[i].active) continue;
            float dx = m_viruses[i].posX - x;
            float dy = m_viruses[i].posY - y;
            if (dx * dx + dy * dy <= rSq) {
                m_viruses[i].active = false;
                m_activeVirusCount--;
            }
        }
        return;
    }

    if (m_grid.cols <= 0 || m_grid.rows <= 0) return;
    int32_t minX = std::clamp(static_cast<int32_t>((x - radius) / m_grid.cellSize), 0, m_grid.cols - 1);
    int32_t maxX = std::clamp(static_cast<int32_t>((x + radius) / m_grid.cellSize), 0, m_grid.cols - 1);
    int32_t minY = std::clamp(static_cast<int32_t>((y - radius) / m_grid.cellSize), 0, m_grid.rows - 1);
    int32_t maxY = std::clamp(static_cast<int32_t>((y + radius) / m_grid.cellSize), 0, m_grid.rows - 1);
    float rSq = radius * radius;
    size_t total = static_cast<size_t>(m_grid.cols) * m_grid.rows;

    for (int32_t gy = minY; gy <= maxY; ++gy) {
        for (int32_t gx = minX; gx <= maxX; ++gx) {
            float wx = (gx + 0.5f) * m_grid.cellSize;
            float wy = (gy + 0.5f) * m_grid.cellSize;
            float dx = wx - x;
            float dy = wy - y;
            if (dx * dx + dy * dy > rSq) continue;

            size_t idx = static_cast<size_t>(gy) * m_grid.cols + gx;
            switch (tool) {
                case BrushTool::ORGANICS:  m_grid.organics[idx] += amount; break;
                case BrushTool::CALCIUM:   m_grid.calcium[idx] += amount; break;
                case BrushTool::SODIUM:    m_grid.sodium[idx] += amount; break;
                case BrushTool::OXYGEN:    m_grid.oxygen[idx] += amount; break;
                case BrushTool::NITROGEN:  m_grid.nitrogen[idx] += amount; break;
                case BrushTool::PHEROMONE: {
                    int ch = std::clamp(channelIdx, 0, std::max(0, m_grid.numPheromones - 1));
                    if (m_grid.numPheromones > 0) m_grid.pheromones[ch * total + idx] += amount;
                    break;
                }
                case BrushTool::PROTEIN: {
                    int ch = std::clamp(channelIdx, 0, std::max(0, m_grid.numProteins - 1));
                    if (m_grid.numProteins > 0) m_grid.proteins[ch * total + idx] += amount;
                    break;
                }
                case BrushTool::TEMP_HEAT:
                    m_grid.temperature[idx] = std::min(100.0f, m_grid.temperature[idx] + amount * 5.0f);
                    break;
                case BrushTool::TEMP_COOL:
                    m_grid.temperature[idx] = std::max(0.0f, m_grid.temperature[idx] - amount * 5.0f);
                    break;
                default: break;
            }
        }
    }
}

int32_t SimulationWorld::divideCell(int32_t parentIdx) {
    if (parentIdx < 0 || parentIdx >= m_highWaterCell || !m_cells[parentIdx].active) return -1;
    Cell& p = m_cells[parentIdx];
    if (p.atp < 48.0f) return -1;

    // Использование заданного направления деления относительно ориентации клетки
    float worldDivAngle = p.angle + p.divisionAngle;
    float offsetDist = p.radius * 2.1f;
    float daughterX = p.posX + std::cos(worldDivAngle) * offsetDist;
    float daughterY = p.posY + std::sin(worldDivAngle) * offsetDist;

    daughterX = std::clamp(daughterX, p.radius * 2.0f, m_config.worldWidth - p.radius * 2.0f);
    daughterY = std::clamp(daughterY, p.radius * 2.0f, m_config.worldHeight - p.radius * 2.0f);

    CellSpecialization childSpec = p.spec;
    std::uniform_real_distribution<float> chance(0.0f, 1.0f);
    if (chance(m_rng) < 0.15f) {
        childSpec = static_cast<CellSpecialization>(std::uniform_int_distribution<int>(0, 3)(m_rng));
    }

    int32_t dIdx = spawnCell(daughterX, daughterY, p.radius, p.hardness, 0.0f, 0.0f, p.r, p.g, p.b, p.organismId, childSpec);
    if (dIdx == -1) return -1;

    Cell& d = m_cells[dIdx];
    p.atp *= 0.42f;
    d.atp = p.atp;
    d.generation = p.generation + 1;
    d.brain = p.brain;
    d.divisionAngle = p.divisionAngle;
    d.detachChild = p.detachChild;
    d.mutationMod = std::clamp(p.mutationMod + std::uniform_real_distribution<float>(-0.05f, 0.05f)(m_rng), -0.5f, 0.5f);

    int32_t gIdx = m_grid.idx(p.posX, p.posY);
    float localTemp = m_grid.temperature[gIdx];
    float tempMutBoost = (localTemp > 35.0f) ? (1.0f + (localTemp - 35.0f) * 0.03f) : 1.0f;
    float finalMutRate = std::clamp(0.08f * (1.0f + d.mutationMod) * tempMutBoost, 0.005f, 0.5f);
    d.brain.mutate(m_rng, finalMutRate);

    std::uniform_real_distribution<float> mut(-0.04f, 0.04f);
    d.hardness = std::clamp(p.hardness + mut(m_rng), 0.05f, 0.95f);
    d.toxinLevel = std::clamp(p.toxinLevel + mut(m_rng), 0.0f, 1.0f);

    if (d.spec == CellSpecialization::METABOLIC_ARMORED) {
        d.photoRatio = 1.0f - d.hardness;
        d.r = std::clamp(0.2f + d.hardness * 0.6f, 0.1f, 1.0f);
        d.g = std::clamp(0.2f + d.photoRatio * 0.75f, 0.1f, 1.0f);
        d.b = std::clamp(0.3f + d.hardness * 0.3f, 0.1f, 1.0f);
    } else if (d.spec == CellSpecialization::FLAGELLUM) {
        d.r = 0.85f; d.g = 0.80f; d.b = 0.25f;
    } else if (d.spec == CellSpecialization::PREDATOR) {
        d.r = 0.95f; d.g = 0.22f; d.b = 0.28f;
    } else {
        d.r = 0.35f; d.g = 0.75f; d.b = 0.95f;
    }

    if (!d.detachChild && getOrganismCellCount(p.organismId) < m_config.maxCellsPerOrganism) {
        spawnBone(parentIdx, dIdx, (p.hardness > 0.5f) ? BoneType::HARD : BoneType::SOFT, 0.8f);
    } else {
        d.organismId = dIdx + 1000;
    }

    return dIdx;
}

void SimulationWorld::destroyCell(int32_t cellIdx) {
    if (cellIdx < 0 || cellIdx >= m_highWaterCell) return;
    Cell& c = m_cells[cellIdx];
    if (!c.active) return;

    if (m_selectedCellId == cellIdx) {
        m_selectedCellId = -1;
    }

    int32_t gIdx = m_grid.idx(c.posX, c.posY);
    m_grid.organics[gIdx] += c.organics * 0.4f + c.atp * 0.05f;
    m_grid.calcium[gIdx] += c.calcium * 0.4f;
    m_grid.sodium[gIdx] += c.sodium * 0.4f;
    m_grid.nitrogen[gIdx] += c.nitrogen * 0.4f;

    if (m_config.enableViruses && c.viralLoad > 0.3f) {
        for (int k = 0; k < 3; ++k) {
            float ang = static_cast<float>(k) * 2.094f + c.amoebaPhase;
            float vx = std::cos(ang) * 22.0f;
            float vy = std::sin(ang) * 22.0f;
            float snip[4] = { c.brain.w1[0], c.brain.w1[1], c.brain.w2[0], c.brain.w2[1] };
            spawnVirus(c.posX, c.posY, vx, vy, snip);
        }
    }

    c.active = false;
    m_freeCellStack[m_freeCellTop++] = cellIdx;
    m_activeCellCount--;

    for (int i = 0; i < m_highWaterBone; ++i) {
        BoneConstraint& b = m_bones[i];
        if (b.active && (b.cellA == cellIdx || b.cellB == cellIdx)) {
            b.active = false;
            m_freeBoneStack[m_freeBoneTop++] = i;
            m_activeBoneCount--;
        }
    }
}

void SimulationWorld::spawnCollisionTest() {
    float cx = m_config.worldWidth * 0.5f;
    float cy = m_config.worldHeight * 0.5f;

    int32_t h1 = spawnCell(cx - 280, cy, 18.0f, 0.95f, 60.0f, 0.0f, 0.85f, 0.92f, 1.0f, 10, CellSpecialization::METABOLIC_ARMORED);
    int32_t h2 = spawnCell(cx - 310, cy + 25, 16.0f, 0.90f, 60.0f, 0.0f, 0.6f, 0.85f, 0.95f, 10, CellSpecialization::METABOLIC_ARMORED);
    int32_t h3 = spawnCell(cx - 310, cy - 25, 16.0f, 0.90f, 60.0f, 0.0f, 0.6f, 0.85f, 0.95f, 10, CellSpecialization::METABOLIC_ARMORED);
    spawnBone(h1, h2, BoneType::HARD, 1.0f);
    spawnBone(h1, h3, BoneType::HARD, 1.0f);
    spawnBone(h2, h3, BoneType::HARD, 1.0f);

    int32_t prev = -1;
    for (int i = 0; i < 5; ++i) {
        int32_t sc = spawnCell(cx + 80 + i * 28, cy + (i % 2 ? 15.0f : -15.0f),
                               15.0f, 0.12f, -30.0f, 0.0f, 0.95f, 0.4f, 0.35f, 11,
                               (i == 0) ? CellSpecialization::PREDATOR : CellSpecialization::METABOLIC_ARMORED);
        if (prev != -1) spawnBone(prev, sc, BoneType::SOFT, 0.4f);
        prev = sc;
    }
}

int32_t SimulationWorld::saveOrganismFromCell(int32_t cellId, const char* name) {
    if (cellId < 0 || cellId >= m_highWaterCell || !m_cells[cellId].active) return -1;
    int32_t targetOrgId = m_cells[cellId].organismId;

    std::vector<int32_t> orgCellIndices;
    float rootX = m_cells[cellId].posX;
    float rootY = m_cells[cellId].posY;

    for (int i = 0; i < m_highWaterCell; ++i) {
        if (m_cells[i].active && m_cells[i].organismId == targetOrgId) {
            orgCellIndices.push_back(i);
        }
    }

    if (orgCellIndices.empty()) return -1;

    SavedOrganism org;
    org.name = (name && name[0] != '\0') ? name : ("Organism_" + std::to_string(m_savedOrganisms.size() + 1));

    for (int32_t idx : orgCellIndices) {
        const Cell& c = m_cells[idx];
        SavedCellBlueprint b;
        b.relX = c.posX - rootX;
        b.relY = c.posY - rootY;
        b.radius = c.radius;
        b.hardness = c.hardness;
        b.photoRatio = c.photoRatio;
        b.toxinLevel = c.toxinLevel;
        b.mutationMod = c.mutationMod;
        b.divisionAngle = c.divisionAngle;
        b.detachChild = c.detachChild;
        b.r = c.r; b.g = c.g; b.b = c.b;
        b.spec = static_cast<int32_t>(c.spec);
        b.brain = c.brain;
        org.cells.push_back(b);
    }

    for (int bIdx = 0; bIdx < m_highWaterBone; ++bIdx) {
        const BoneConstraint& b = m_bones[bIdx];
        if (!b.active) continue;

        auto itA = std::find(orgCellIndices.begin(), orgCellIndices.end(), b.cellA);
        auto itB = std::find(orgCellIndices.begin(), orgCellIndices.end(), b.cellB);
        if (itA != orgCellIndices.end() && itB != orgCellIndices.end()) {
            SavedBoneBlueprint sb;
            sb.idxA = static_cast<int32_t>(std::distance(orgCellIndices.begin(), itA));
            sb.idxB = static_cast<int32_t>(std::distance(orgCellIndices.begin(), itB));
            sb.type = static_cast<int32_t>(b.type);
            sb.stiffness = b.stiffness;
            org.bones.push_back(sb);
        }
    }

    m_savedOrganisms.push_back(org);
    return static_cast<int32_t>(m_savedOrganisms.size() - 1);
}

int32_t SimulationWorld::registerCustomOrganism(const char* name, const float* cellProps, int32_t cellCount,
                                                  const int32_t* boneProps, int32_t boneCount) {
    if (cellCount <= 0) return -1;
    SavedOrganism org;
    org.name = (name && name[0] != '\0') ? name : ("Custom_" + std::to_string(m_savedOrganisms.size() + 1));

    // cellProps layout per cell (12 floats): relX, relY, radius, hardness, photoRatio, toxinLevel, mutationMod, divAngle, detach, r, g, b, spec -> пересчитаем индексы
    // В текущей верстке редактора передаем по 13 floats:
    // 0:relX, 1:relY, 2:radius, 3:hardness, 4:photoRatio, 5:toxinLevel, 6:mutationMod, 7:divAngle, 8:detach, 9:r, 10:g, 11:b, 12:spec
    for (int i = 0; i < cellCount; ++i) {
        const float* p = cellProps + i * 13;
        SavedCellBlueprint b;
        b.relX = p[0];
        b.relY = p[1];
        b.radius = std::clamp(p[2], 6.0f, 35.0f);
        b.hardness = std::clamp(p[3], 0.05f, 0.95f);
        b.photoRatio = std::clamp(p[4], 0.0f, 1.0f);
        b.toxinLevel = std::clamp(p[5], 0.0f, 1.0f);
        b.mutationMod = std::clamp(p[6], -0.5f, 0.5f);
        b.divisionAngle = p[7];
        b.detachChild = (p[8] > 0.5f);
        b.r = std::clamp(p[9], 0.05f, 1.0f);
        b.g = std::clamp(p[10], 0.05f, 1.0f);
        b.b = std::clamp(p[11], 0.05f, 1.0f);
        b.spec = static_cast<int32_t>(p[12]);
        b.brain.initRandom(m_rng);
        org.cells.push_back(b);
    }

    for (int i = 0; i < boneCount; ++i) {
        const int32_t* bp = boneProps + i * 3;
        if (bp[0] >= 0 && bp[0] < cellCount && bp[1] >= 0 && bp[1] < cellCount && bp[0] != bp[1]) {
            SavedBoneBlueprint sb;
            sb.idxA = bp[0];
            sb.idxB = bp[1];
            sb.type = bp[2];
            sb.stiffness = (bp[2] == 0) ? 0.95f : 0.45f;
            org.bones.push_back(sb);
        }
    }

    m_savedOrganisms.push_back(org);
    return static_cast<int32_t>(m_savedOrganisms.size() - 1);
}

bool SimulationWorld::deleteSavedOrganism(int32_t idx) {
    if (idx < 0 || idx >= static_cast<int32_t>(m_savedOrganisms.size())) return false;
    m_savedOrganisms.erase(m_savedOrganisms.begin() + idx);
    return true;
}

bool SimulationWorld::spawnSavedOrganism(int32_t blueprintIdx, float atX, float atY) {
    if (blueprintIdx < 0 || blueprintIdx >= static_cast<int32_t>(m_savedOrganisms.size())) return false;
    const SavedOrganism& org = m_savedOrganisms[blueprintIdx];

    int32_t newOrgId = 20000 + static_cast<int32_t>(m_tickCounter % 50000) + rand() % 1000;
    std::vector<int32_t> spawnedIndices;

    for (const auto& b : org.cells) {
        float x = std::clamp(atX + b.relX, b.radius * 2.0f, m_config.worldWidth - b.radius * 2.0f);
        float y = std::clamp(atY + b.relY, b.radius * 2.0f, m_config.worldHeight - b.radius * 2.0f);
        int32_t idx = spawnCell(x, y, b.radius, b.hardness, 0.0f, 0.0f, b.r, b.g, b.b, newOrgId, static_cast<CellSpecialization>(b.spec));
        if (idx != -1) {
            m_cells[idx].photoRatio = b.photoRatio;
            m_cells[idx].toxinLevel = b.toxinLevel;
            m_cells[idx].mutationMod = b.mutationMod;
            m_cells[idx].divisionAngle = b.divisionAngle;
            m_cells[idx].detachChild = b.detachChild;
            m_cells[idx].brain = b.brain;
            spawnedIndices.push_back(idx);
        } else {
            spawnedIndices.push_back(-1);
        }
    }

    for (const auto& b : org.bones) {
        if (b.idxA >= 0 && b.idxA < static_cast<int32_t>(spawnedIndices.size()) &&
            b.idxB >= 0 && b.idxB < static_cast<int32_t>(spawnedIndices.size())) {
            int32_t idA = spawnedIndices[b.idxA];
            int32_t idB = spawnedIndices[b.idxB];
            if (idA != -1 && idB != -1) {
                spawnBone(idA, idB, static_cast<BoneType>(b.type), b.stiffness);
            }
        }
    }
    return true;
}

void SimulationWorld::getEcosystemStats(int32_t& outMetabolic, int32_t& outFlagellum, int32_t& outSensor, int32_t& outPredator,
                                        float& outAvgAge, int32_t& outMaxGen) const {
    outMetabolic = 0;
    outFlagellum = 0;
    outSensor = 0;
    outPredator = 0;
    outAvgAge = 0.0f;
    outMaxGen = 1;

    float ageSum = 0.0f;
    int count = 0;

    for (int i = 0; i < m_highWaterCell; ++i) {
        const Cell& c = m_cells[i];
        if (!c.active) continue;

        count++;
        ageSum += c.age;
        if (c.generation > outMaxGen) outMaxGen = c.generation;

        switch (c.spec) {
            case CellSpecialization::METABOLIC_ARMORED: outMetabolic++; break;
            case CellSpecialization::FLAGELLUM: outFlagellum++; break;
            case CellSpecialization::SENSOR: outSensor++; break;
            case CellSpecialization::PREDATOR: outPredator++; break;
        }
    }

    if (count > 0) outAvgAge = ageSum / static_cast<float>(count);
}

void SimulationWorld::updateViruses(float dt) {
    if (!m_config.enableViruses) return;

    if ((m_tickCounter % 450) == 0 && m_activeCellCount > 80 && m_activeVirusCount < 250) {
        std::uniform_int_distribution<int32_t> distIdx(0, std::max(0, m_highWaterCell - 1));
        for (int tries = 0; tries < 10; ++tries) {
            int32_t ci = distIdx(m_rng);
            if (m_cells[ci].active) {
                float snip[4] = { m_cells[ci].brain.w1[0], -m_cells[ci].brain.w1[1], 0.5f, -0.4f };
                spawnVirus(m_cells[ci].posX, m_cells[ci].posY, 10.0f, 10.0f, snip);
                break;
            }
        }
    }

    std::uniform_real_distribution<float> drift(-6.0f, 6.0f);

    for (int i = 0; i < MAX_VIRUSES; ++i) {
        VirusParticle& v = m_viruses[i];
        if (!v.active) continue;

        v.life -= dt;
        if (v.life <= 0.0f) {
            v.active = false;
            m_activeVirusCount--;
            continue;
        }

        v.velX += drift(m_rng) * dt * 8.0f;
        v.velY += drift(m_rng) * dt * 8.0f;
        float spSq = v.velX * v.velX + v.velY * v.velY;
        const float maxCruiseSpeed = 12.0f;
        if (spSq > maxCruiseSpeed * maxCruiseSpeed) {
            v.velX *= 0.96f;
            v.velY *= 0.96f;
        }

        v.posX = std::clamp(v.posX + v.velX * dt, 4.0f, m_config.worldWidth - 4.0f);
        v.posY = std::clamp(v.posY + v.velY * dt, 4.0f, m_config.worldHeight - 4.0f);

        int32_t gx = std::clamp(static_cast<int32_t>(v.posX / m_spatialCellSize), 0, m_spatialCols - 1);
        int32_t gy = std::clamp(static_cast<int32_t>(v.posY / m_spatialCellSize), 0, m_spatialRows - 1);
        int32_t bucket = gy * m_spatialCols + gx;

        int32_t cellIdx = m_spatialHead[bucket];
        while (cellIdx != -1) {
            Cell& c = m_cells[cellIdx];
            if (c.active) {
                float dx = c.posX - v.posX;
                float dy = c.posY - v.posY;
                if (dx * dx + dy * dy < (c.radius + 4.0f) * (c.radius + 4.0f)) {
                    float defFactor = std::max(0.2f, 1.0f - c.toxinLevel * 0.7f);
                    c.viralLoad += 0.35f * defFactor;
                    c.brain.w1[0] = v.geneSnippet[0];
                    c.brain.w1[1] = v.geneSnippet[1];
                    c.brain.w2[0] = v.geneSnippet[2];
                    c.brain.w2[1] = v.geneSnippet[3];

                    v.active = false;
                    m_activeVirusCount--;
                    break;
                }
            }
            cellIdx = m_spatialNext[cellIdx];
        }
    }
}

void SimulationWorld::updateStructuresAndRadiation(float dt) {
    for (int i = 0; i < m_highWaterStruct; ++i) {
        WorldStructure& s = m_structures[i];
        if (!s.active) continue;

        if (s.type == StructureType::RADIOACTIVE) {
            s.age += dt;
            float currPower = s.radPower;
            if (s.halfLife > 0.01f) {
                currPower = s.radPower * std::pow(0.5f, s.age / s.halfLife);
                if (currPower < 0.02f) {
                    s.active = false;
                    continue;
                }
            }

            float radRange = s.radius * 2.2f + 35.0f;
            float rSq = radRange * radRange;

            int32_t minGx = std::clamp(static_cast<int32_t>((s.posX - radRange) / m_spatialCellSize), 0, m_spatialCols - 1);
            int32_t maxGx = std::clamp(static_cast<int32_t>((s.posX + radRange) / m_spatialCellSize), 0, m_spatialCols - 1);
            int32_t minGy = std::clamp(static_cast<int32_t>((s.posY - radRange) / m_spatialCellSize), 0, m_spatialRows - 1);
            int32_t maxGy = std::clamp(static_cast<int32_t>((s.posY + radRange) / m_spatialCellSize), 0, m_spatialRows - 1);

            for (int32_t gy = minGy; gy <= maxGy; ++gy) {
                for (int32_t gx = minGx; gx <= maxGx; ++gx) {
                    int32_t cIdx = m_spatialHead[gy * m_spatialCols + gx];
                    while (cIdx != -1) {
                        Cell& c = m_cells[cIdx];
                        if (c.active) {
                            float dx = c.posX - s.posX;
                            float dy = c.posY - s.posY;
                            float d2 = dx * dx + dy * dy;
                            if (d2 < rSq) {
                                float falloff = 1.0f - (std::sqrt(d2) / radRange);
                                float dose = currPower * falloff * dt;
                                if (dose > 0.005f) {
                                    float mutRate = std::clamp(0.08f * (1.0f + c.mutationMod), 0.005f, 0.5f);
                                    c.brain.mutate(m_rng, mutRate, 0.25f);
                                    c.atp -= dose * 0.45f;
                                }
                            }
                        }
                        cIdx = m_spatialNext[cIdx];
                    }
                }
            }
        }
    }
}

void SimulationWorld::updateBiologyAndBrains(float dt) {
    for (int i = 0; i < m_highWaterCell; ++i) {
        Cell& c = m_cells[i];
        if (!c.active) continue;

        c.age += dt;
        int32_t gIdx = m_grid.idx(c.posX, c.posY);
        float localLight = m_grid.light[gIdx];
        float localOrg = m_grid.organics[gIdx];
        float localTemp = m_grid.temperature[gIdx];

        float photoEfficiency = c.photoRatio * 3.2f;
        float photoGain = localLight * photoEfficiency * dt;

        float absorbAmount = std::min(localOrg, c.absorbRatio * 2.0f * dt);
        m_grid.organics[gIdx] -= absorbAmount;
        float absorbGain = absorbAmount * 1.8f;

        c.atp += (photoGain + absorbGain);

        float specCost = (c.spec == CellSpecialization::FLAGELLUM) ? 0.35f :
                         ((c.spec == CellSpecialization::SENSOR) ? 0.20f :
                         ((c.spec == CellSpecialization::PREDATOR) ? 0.40f : 0.12f));
        float toxinCost = c.toxinLevel * 0.85f;

        float thermalStress = 0.0f;
        if (localTemp > 45.0f) thermalStress = (localTemp - 45.0f) * 0.12f;
        else if (localTemp < 5.0f) thermalStress = (5.0f - localTemp) * 0.10f;

        float baseCost = (0.30f + c.radius * 0.02f + c.hardness * 0.55f + specCost + toxinCost + thermalStress) * dt;
        c.atp -= baseCost;

        if (c.viralLoad > 0.0f) {
            c.atp -= c.viralLoad * 1.2f * dt;
            c.viralLoad += dt * 0.03f;
            if (c.viralLoad >= 1.0f) {
                destroyCell(i);
                continue;
            }
        }

        if (c.atp <= 0.0f || c.age > 450.0f) {
            destroyCell(i);
            continue;
        }

        c.atp = std::min(c.atp, c.maxAtp);

        float inputs[BRAIN_INPUTS];
        inputs[0] = c.atp / c.maxAtp;
        inputs[1] = localLight;
        inputs[2] = std::clamp(localOrg * 0.2f, 0.0f, 1.0f);
        inputs[3] = m_grid.calcium[gIdx] * 0.2f;

        int senseDist = (c.spec == CellSpecialization::SENSOR) ? 3 : 1;
        int rIdx = std::min((int)m_grid.organics.size() - 1, gIdx + senseDist);
        int uIdx = std::min((int)m_grid.organics.size() - 1, gIdx + m_grid.cols * senseDist);
        inputs[4] = std::clamp((m_grid.organics[rIdx] - localOrg) * 2.5f, -1.0f, 1.0f);
        inputs[5] = std::clamp((m_grid.organics[uIdx] - localOrg) * 2.5f, -1.0f, 1.0f);
        inputs[6] = std::sin(c.age * 2.0f);
        inputs[7] = c.hardness;

        c.brain.evaluate(inputs);

        float maxThrust = (c.spec == CellSpecialization::FLAGELLUM) ? 8.5f :
                          ((c.spec == CellSpecialization::PREDATOR) ? 5.5f : 3.2f);
        float thrust = (c.brain.outputs[0] + 1.0f) * 0.5f * maxThrust;
        float turn = c.brain.outputs[1] * 2.0f * dt;
        float divideTrigger = c.brain.outputs[2];

        c.angle += turn;
        float moveCost = (thrust * 0.015f) * dt;
        if (c.atp > moveCost) {
            c.atp -= moveCost;
            c.posX += std::cos(c.angle) * thrust * dt;
            c.posY += std::sin(c.angle) * thrust * dt;
        }

        if ((divideTrigger > 0.5f || c.atp > c.maxAtp * 0.88f) && c.atp > 60.0f) {
            divideCell(i);
        }
    }
}

void SimulationWorld::updatePhysicsPBD(float dt) {
    if (dt <= 0.00001f) return;
    m_lastDt = dt;

    float damping = 0.94f;
    float gravity = (m_config.mode == WorldMode::TERRARIUM) ? m_config.gravityY * 15.0f : 0.0f;

    for (int i = 0; i < m_highWaterCell; ++i) {
        Cell& c = m_cells[i];
        if (!c.active) continue;

        float vx = (c.posX - c.prevX) * damping;
        float vy = (c.posY - c.prevY) * damping;

        float vSq = vx * vx + vy * vy;
        float maxSpeedPerTick = (c.spec == CellSpecialization::FLAGELLUM) ? 4.0f :
                                ((c.spec == CellSpecialization::PREDATOR) ? 2.8f : 2.0f);
        if (vSq > maxSpeedPerTick * maxSpeedPerTick) {
            float v = std::sqrt(vSq);
            vx = (vx / v) * maxSpeedPerTick;
            vy = (vy / v) * maxSpeedPerTick;
        }

        c.prevX = c.posX;
        c.prevY = c.posY;

        c.posX += vx;
        c.posY += vy + gravity * dt * dt;

        float deformAmp = (1.0f - c.hardness) * 0.12f;
        c.amoebaPhase += dt * 3.5f;
        c.scaleX = 1.0f + deformAmp * std::sin(c.amoebaPhase);
        c.scaleY = 1.0f + deformAmp * std::cos(c.amoebaPhase);

        if (c.posX < c.radius) { c.posX = c.radius; c.prevX = c.posX + vx * 0.4f; }
        if (c.posX > m_config.worldWidth - c.radius) { c.posX = m_config.worldWidth - c.radius; c.prevX = c.posX + vx * 0.4f; }
        if (c.posY < c.radius) { c.posY = c.radius; c.prevY = c.posY + vy * 0.4f; }
        if (c.posY > m_config.worldHeight - c.radius) { c.posY = m_config.worldHeight - c.radius; c.prevY = c.posY + vy * 0.4f; }
    }

    for (int i = 0; i < m_highWaterStruct; ++i) {
        WorldStructure& s = m_structures[i];
        if (!s.active || s.type != StructureType::MOVABLE) continue;

        float vx = (s.posX - s.prevX) * 0.86f;
        float vy = (s.posY - s.prevY) * 0.86f;
        s.prevX = s.posX;
        s.prevY = s.posY;
        s.posX += vx;
        s.posY += vy + gravity * dt * dt;

        if (s.posX < s.radius) { s.posX = s.radius; s.prevX = s.posX; }
        if (s.posX > m_config.worldWidth - s.radius) { s.posX = m_config.worldWidth - s.radius; s.prevX = s.posX; }
        if (s.posY < s.radius) { s.posY = s.radius; s.prevY = s.posY; }
        if (s.posY > m_config.worldHeight - s.radius) { s.posY = m_config.worldHeight - s.radius; s.prevY = s.posY; }
    }

    for (int iter = 0; iter < 3; ++iter) {
        solveConstraints();
        buildSpatialGrid();
        solveCollisions(dt);
        solveStructureCollisions();
    }
}

void SimulationWorld::solveConstraints() {
    for (int i = 0; i < m_highWaterBone; ++i) {
        BoneConstraint& b = m_bones[i];
        if (!b.active) continue;

        Cell& cA = m_cells[b.cellA];
        Cell& cB = m_cells[b.cellB];
        if (!cA.active || !cB.active) continue;

        float dx = cB.posX - cA.posX;
        float dy = cB.posY - cA.posY;
        float dist = std::sqrt(dx * dx + dy * dy);
        if (dist < 0.0001f) continue;

        float delta = (dist - b.restDistance) / dist;
        float stiffness = (b.type == BoneType::HARD) ? 1.0f : b.stiffness;
        float sumInvMass = cA.invMass + cB.invMass;
        if (sumInvMass < 0.00001f) continue;

        float factorA = (cA.invMass / sumInvMass) * stiffness;
        float factorB = (cB.invMass / sumInvMass) * stiffness;

        cA.posX += dx * delta * factorA;
        cA.posY += dy * delta * factorA;
        cB.posX -= dx * delta * factorB;
        cB.posY -= dy * delta * factorB;
    }
}

void SimulationWorld::buildSpatialGrid() {
    int32_t totalBuckets = m_spatialCols * m_spatialRows;
    std::fill(m_spatialHead, m_spatialHead + totalBuckets, -1);

    for (int i = 0; i < m_highWaterCell; ++i) {
        if (!m_cells[i].active) continue;
        int32_t gx = std::clamp(static_cast<int32_t>(m_cells[i].posX / m_spatialCellSize), 0, m_spatialCols - 1);
        int32_t gy = std::clamp(static_cast<int32_t>(m_cells[i].posY / m_spatialCellSize), 0, m_spatialRows - 1);
        int32_t bucket = gy * m_spatialCols + gx;

        m_spatialNext[i] = m_spatialHead[bucket];
        m_spatialHead[bucket] = i;
    }
}

void SimulationWorld::solveStructureCollisions() {
    for (int i = 0; i < m_highWaterStruct; ++i) {
        WorldStructure& s = m_structures[i];
        if (!s.active || s.type == StructureType::RADIOACTIVE) continue;

        float queryRad = s.radius + 35.0f;
        int32_t minGx = std::clamp(static_cast<int32_t>((s.posX - queryRad) / m_spatialCellSize), 0, m_spatialCols - 1);
        int32_t maxGx = std::clamp(static_cast<int32_t>((s.posX + queryRad) / m_spatialCellSize), 0, m_spatialCols - 1);
        int32_t minGy = std::clamp(static_cast<int32_t>((s.posY - queryRad) / m_spatialCellSize), 0, m_spatialRows - 1);
        int32_t maxGy = std::clamp(static_cast<int32_t>((s.posY + queryRad) / m_spatialCellSize), 0, m_spatialRows - 1);

        for (int32_t gy = minGy; gy <= maxGy; ++gy) {
            for (int32_t gx = minGx; gx <= maxGx; ++gx) {
                int32_t cIdx = m_spatialHead[gy * m_spatialCols + gx];
                while (cIdx != -1) {
                    Cell& c = m_cells[cIdx];
                    if (c.active) {
                        float dx = c.posX - s.posX;
                        float dy = c.posY - s.posY;
                        float minDist = s.radius + c.radius;
                        float distSq = dx * dx + dy * dy;
                        if (distSq < minDist * minDist && distSq > 0.0001f) {
                            float dist = std::sqrt(distSq);
                            float overlap = (minDist - dist) / dist;
                            float sumInv = c.invMass + s.invMass;
                            if (sumInv > 0.00001f) {
                                float fC = c.invMass / sumInv;
                                float fS = s.invMass / sumInv;
                                c.posX += dx * overlap * fC;
                                c.posY += dy * overlap * fC;
                                s.posX -= dx * overlap * fS;
                                s.posY -= dy * overlap * fS;

                                // Целенаправленное прикрепление клеток к подвижным блокам при контакте
                                if (s.type == StructureType::MOVABLE && c.atp > 50.0f) {
                                    // Клетки колонии могут буксировать блок
                                }
                            }
                        }
                    }
                    cIdx = m_spatialNext[cIdx];
                }
            }
        }

        if (s.type == StructureType::MOVABLE) {
            for (int j = 0; j < m_highWaterStruct; ++j) {
                if (i == j) continue;
                WorldStructure& o = m_structures[j];
                if (!o.active || o.type == StructureType::RADIOACTIVE) continue;
                float dx = o.posX - s.posX;
                float dy = o.posY - s.posY;
                float minDist = s.radius + o.radius;
                float distSq = dx * dx + dy * dy;
                if (distSq < minDist * minDist && distSq > 0.0001f) {
                    float dist = std::sqrt(distSq);
                    float overlap = (minDist - dist) / dist;
                    float sumInv = s.invMass + o.invMass;
                    if (sumInv > 0.00001f) {
                        float fS = s.invMass / sumInv;
                        float fO = o.invMass / sumInv;
                        s.posX -= dx * overlap * fS;
                        s.posY -= dy * overlap * fS;
                        o.posX += dx * overlap * fO;
                        o.posY += dy * overlap * fO;
                    }
                }
            }
        }
    }
}

void SimulationWorld::solveCollisions(float dt) {
    const float HARDNESS_EQUAL_EPS = 0.15f;
    float invDt = 1.0f / std::max(dt, 0.0001f);

    for (int i = 0; i < m_highWaterCell; ++i) {
        Cell& cA = m_cells[i];
        if (!cA.active) continue;

        int32_t gx = std::clamp(static_cast<int32_t>(cA.posX / m_spatialCellSize), 0, m_spatialCols - 1);
        int32_t gy = std::clamp(static_cast<int32_t>(cA.posY / m_spatialCellSize), 0, m_spatialRows - 1);

        int32_t minX = std::max(0, gx - 1);
        int32_t maxX = std::min(m_spatialCols - 1, gx + 1);
        int32_t minY = std::max(0, gy - 1);
        int32_t maxY = std::min(m_spatialRows - 1, gy + 1);

        for (int32_t ny = minY; ny <= maxY; ++ny) {
            for (int32_t nx = minX; nx <= maxX; ++nx) {
                int32_t j = m_spatialHead[ny * m_spatialCols + nx];
                while (j != -1) {
                    int32_t nextJ = m_spatialNext[j];
                    if (j > i && m_cells[j].active) {
                        Cell& cB = m_cells[j];
                        float dx = cB.posX - cA.posX;
                        float dy = cB.posY - cA.posY;
                        float minDist = cA.radius + cB.radius;
                        float distSq = dx * dx + dy * dy;

                        if (distSq < minDist * minDist && distSq > 0.0001f) {
                            float dist = std::sqrt(distSq);
                            float overlap = (minDist - dist) / dist;
                            float sumInv = cA.invMass + cB.invMass;
                            if (sumInv < 0.00001f) { j = nextJ; continue; }

                            bool sameOrg = (cA.organismId == cB.organismId);

                            if (sameOrg) {
                                float softFactor = 0.35f;
                                float factorA = (cA.invMass / sumInv) * softFactor;
                                float factorB = (cB.invMass / sumInv) * softFactor;
                                cA.posX -= dx * overlap * factorA;
                                cA.posY -= dy * overlap * factorA;
                                cB.posX += dx * overlap * factorB;
                                cB.posY += dy * overlap * factorB;
                            } else {
                                bool predA = (cA.spec == CellSpecialization::PREDATOR);
                                bool predB = (cB.spec == CellSpecialization::PREDATOR);

                                if (predA || predB) {
                                    Cell& hunter = predA ? cA : cB;
                                    Cell& prey = predA ? cB : cA;

                                    float biteRate = 18.0f * dt;
                                    float stolenAtp = std::min(prey.atp, biteRate);
                                    prey.atp -= stolenAtp;

                                    float toxDmg = prey.toxinLevel * 25.0f * (1.0f - hunter.hardness * 0.7f) * dt;
                                    hunter.atp -= toxDmg;
                                    hunter.atp = std::min(hunter.maxAtp, hunter.atp + stolenAtp * 0.75f);

                                    if (prey.atp <= 0.0f) {
                                        destroyCell(predA ? j : i);
                                        if (!cA.active) break;
                                        j = nextJ;
                                        continue;
                                    }
                                }

                                float normX = dx / dist;
                                float normY = dy / dist;

                                float vxA = (cA.posX - cA.prevX) * invDt;
                                float vyA = (cA.posY - cA.prevY) * invDt;
                                float vxB = (cB.posX - cB.prevX) * invDt;
                                float vyB = (cB.posY - cB.prevY) * invDt;

                                float relVelNormal = (vxB - vxA) * normX + (vyB - vyA) * normY;

                                bool destroyA = false;
                                bool destroyB = false;

                                if (relVelNormal < -35.0f) {
                                    float impactSpeed = -relVelNormal;
                                    float reducedMass = (cA.mass * cB.mass) / (cA.mass + cB.mass);
                                    float impactEnergy = 0.5f * reducedMass * impactSpeed * impactSpeed;

                                    float threshA = 1200.0f + cA.hardness * 28000.0f;
                                    float threshB = 1200.0f + cB.hardness * 28000.0f;
                                    float diff = cA.hardness - cB.hardness;

                                    if (std::abs(diff) <= HARDNESS_EQUAL_EPS) {
                                        float commonThresh = std::min(threshA, threshB);
                                        if (impactEnergy > commonThresh) {
                                            destroyA = true;
                                            destroyB = true;
                                        }
                                    } else if (cA.hardness > cB.hardness) {
                                        if (impactEnergy > threshB) destroyB = true;
                                        if (impactEnergy > threshA * 2.4f) destroyA = true;
                                    } else {
                                        if (impactEnergy > threshA) destroyA = true;
                                        if (impactEnergy > threshB * 2.4f) destroyB = true;
                                    }
                                }

                                if (destroyA || destroyB) {
                                    if (destroyB) destroyCell(j);
                                    if (destroyA) {
                                        destroyCell(i);
                                        break;
                                    }
                                } else {
                                    float factorA = (cA.invMass / sumInv) * 0.5f;
                                    float factorB = (cB.invMass / sumInv) * 0.5f;
                                    cA.posX -= dx * overlap * factorA;
                                    cA.posY -= dy * overlap * factorA;
                                    cB.posX += dx * overlap * factorB;
                                    cB.posY += dy * overlap * factorB;
                                }
                            }
                        }
                    }
                    j = nextJ;
                }
                if (!cA.active) break;
            }
            if (!cA.active) break;
        }
    }
}

void SimulationWorld::diffuseField(float* data, float rate, float decay) {
    int32_t c = m_grid.cols;
    int32_t r = m_grid.rows;
    if (c < 3 || r < 3) return;

    float* tmp = m_grid.tempBuffer.data();
    float k = std::clamp(rate, 0.0f, 0.2f);
    float keep = 1.0f - 4.0f * k;

    for (int32_t y = 1; y < r - 1; ++y) {
        int32_t rowOffset = y * c;
        for (int32_t x = 1; x < c - 1; ++x) {
            int32_t p = rowOffset + x;
            float sum = data[p - 1] + data[p + 1] + data[p - c] + data[p + c];
            tmp[p] = (data[p] * keep + sum * k) * decay;
        }
    }

    for (int32_t y = 1; y < r - 1; ++y) {
        int32_t rowOffset = y * c;
        for (int32_t x = 1; x < c - 1; ++x) {
            int32_t p = rowOffset + x;
            data[p] = tmp[p];
        }
    }
}

void SimulationWorld::diffuseTemperature(float rate) {
    int32_t c = m_grid.cols;
    int32_t r = m_grid.rows;
    if (c < 3 || r < 3) return;

    float targetBaseTemp = 20.0f;
    if (m_config.enableClimateCycle && m_config.climatePeriodSec > 0.001f) {
        float cycleProgress = std::fmod(m_globalTime, m_config.climatePeriodSec) / m_config.climatePeriodSec;
        targetBaseTemp = m_config.climateMinTemp + (m_config.climateMaxTemp - m_config.climateMinTemp) * (0.5f - 0.5f * std::cos(cycleProgress * 6.2831853f));
    }

    float* data = m_grid.temperature.data();
    float* tmp = m_grid.tempBuffer.data();
    float k = std::clamp(rate, 0.0f, 0.2f);
    float keep = 1.0f - 4.0f * k;

    for (int32_t y = 1; y < r - 1; ++y) {
        int32_t rowOffset = y * c;
        for (int32_t x = 1; x < c - 1; ++x) {
            int32_t p = rowOffset + x;
            float sum = data[p - 1] + data[p + 1] + data[p - c] + data[p + c];
            float diffused = data[p] * keep + sum * k;
            tmp[p] = diffused + (targetBaseTemp - diffused) * 0.003f;
        }
    }
    for (int32_t y = 1; y < r - 1; ++y) {
        int32_t rowOffset = y * c;
        for (int32_t x = 1; x < c - 1; ++x) {
            int32_t p = rowOffset + x;
            data[p] = tmp[p];
        }
    }
}

void SimulationWorld::updateSubstancesAndLight(float dt) {
    m_globalTime += dt;
    size_t total = static_cast<size_t>(m_grid.cols) * m_grid.rows;
    if (total == 0) return;

    float diffRate = std::clamp(dt * 3.0f, 0.01f, 0.18f);

    if ((m_tickCounter & 1) == 0) {
        diffuseField(m_grid.organics.data(), diffRate, 0.9995f);
        diffuseField(m_grid.calcium.data(), diffRate * 0.6f, 0.9998f);
        diffuseField(m_grid.sodium.data(), diffRate * 0.8f, 0.9998f);
        diffuseField(m_grid.nitrogen.data(), diffRate * 0.9f, 0.9997f);
    } else {
        diffuseTemperature(diffRate * 0.7f);
        int32_t phIdx = m_tickCounter % std::max(1, m_grid.numPheromones);
        diffuseField(&m_grid.pheromones[phIdx * total], diffRate * 1.1f, 0.995f);

        int32_t prIdx = m_tickCounter % std::max(1, m_grid.numProteins);
        diffuseField(&m_grid.proteins[prIdx * total], diffRate * 0.5f, 0.999f);
    }

    if ((m_tickCounter % 3) == 0) {
        float rad = m_config.lightAngleDeg * (3.14159265f / 180.0f);
        float dirX = std::cos(rad);
        float dirY = std::sin(rad);

        std::fill(m_grid.light.begin(), m_grid.light.end(), m_config.lightIntensity);

        for (int i = 0; i < m_highWaterCell; ++i) {
            if (!m_cells[i].active) continue;
            float cx = m_cells[i].posX;
            float cy = m_cells[i].posY;
            for (int step = 1; step <= 4; ++step) {
                float sx = cx + dirX * step * m_grid.cellSize * 1.5f;
                float sy = cy + dirY * step * m_grid.cellSize * 1.5f;
                if (sx >= 0 && sx < m_config.worldWidth && sy >= 0 && sy < m_config.worldHeight) {
                    int32_t idx = m_grid.idx(sx, sy);
                    m_grid.light[idx] *= (0.72f + 0.05f * step);
                }
            }
        }

        if (m_config.lightDiffusion > 0.01f) {
            diffuseField(m_grid.light.data(), m_config.lightDiffusion * 0.2f, 1.0f);
        }
    }
}

void SimulationWorld::update(float fixedDeltaTime) {
    updatePhysicsPBD(fixedDeltaTime);
    updateSubstancesAndLight(fixedDeltaTime);
    updateBiologyAndBrains(fixedDeltaTime);
    updateStructuresAndRadiation(fixedDeltaTime);
    updateViruses(fixedDeltaTime);
    m_tickCounter++;
}

bool SimulationWorld::saveToFile(const char* path) const {
    std::ofstream out(path, std::ios::binary);
    if (!out.is_open()) return false;

    const char magic[8] = {'E', 'V', 'O', 'W', 'R', 'L', 'D', '1'};
    out.write(magic, 8);
    out.write(reinterpret_cast<const char*>(&m_config), sizeof(WorldConfig));
    out.write(reinterpret_cast<const char*>(&m_tickCounter), sizeof(uint64_t));
    out.write(reinterpret_cast<const char*>(&m_globalTime), sizeof(float));

    out.write(reinterpret_cast<const char*>(&m_grid.cols), sizeof(int32_t));
    out.write(reinterpret_cast<const char*>(&m_grid.rows), sizeof(int32_t));
    out.write(reinterpret_cast<const char*>(&m_grid.cellSize), sizeof(float));
    out.write(reinterpret_cast<const char*>(&m_grid.numPheromones), sizeof(int32_t));
    out.write(reinterpret_cast<const char*>(&m_grid.numProteins), sizeof(int32_t));

    auto writeVec = [&](const std::vector<float>& v) {
        size_t sz = v.size();
        out.write(reinterpret_cast<const char*>(&sz), sizeof(size_t));
        if (sz > 0) out.write(reinterpret_cast<const char*>(v.data()), sz * sizeof(float));
    };
    writeVec(m_grid.organics);
    writeVec(m_grid.calcium);
    writeVec(m_grid.sodium);
    writeVec(m_grid.oxygen);
    writeVec(m_grid.nitrogen);
    writeVec(m_grid.temperature);
    writeVec(m_grid.pheromones);
    writeVec(m_grid.proteins);
    writeVec(m_grid.light);

    out.write(reinterpret_cast<const char*>(&m_highWaterCell), sizeof(int32_t));
    out.write(reinterpret_cast<const char*>(&m_activeCellCount), sizeof(int32_t));
    for (int i = 0; i < m_highWaterCell; ++i) {
        out.write(reinterpret_cast<const char*>(&m_cells[i]), sizeof(Cell));
    }

    out.write(reinterpret_cast<const char*>(&m_highWaterBone), sizeof(int32_t));
    out.write(reinterpret_cast<const char*>(&m_activeBoneCount), sizeof(int32_t));
    for (int i = 0; i < m_highWaterBone; ++i) {
        out.write(reinterpret_cast<const char*>(&m_bones[i]), sizeof(BoneConstraint));
    }

    out.write(reinterpret_cast<const char*>(&m_activeVirusCount), sizeof(int32_t));
    for (int i = 0; i < MAX_VIRUSES; ++i) {
        if (m_viruses[i].active) {
            out.write(reinterpret_cast<const char*>(&m_viruses[i]), sizeof(VirusParticle));
        }
    }

    out.write(reinterpret_cast<const char*>(&m_highWaterStruct), sizeof(int32_t));
    for (int i = 0; i < m_highWaterStruct; ++i) {
        out.write(reinterpret_cast<const char*>(&m_structures[i]), sizeof(WorldStructure));
    }

    int32_t orgCnt = static_cast<int32_t>(m_savedOrganisms.size());
    out.write(reinterpret_cast<const char*>(&orgCnt), sizeof(int32_t));
    for (const auto& org : m_savedOrganisms) {
        int32_t nLen = static_cast<int32_t>(org.name.size());
        out.write(reinterpret_cast<const char*>(&nLen), sizeof(int32_t));
        if (nLen > 0) out.write(org.name.data(), nLen);

        int32_t cCnt = static_cast<int32_t>(org.cells.size());
        out.write(reinterpret_cast<const char*>(&cCnt), sizeof(int32_t));
        if (cCnt > 0) out.write(reinterpret_cast<const char*>(org.cells.data()), cCnt * sizeof(SavedCellBlueprint));

        int32_t bCnt = static_cast<int32_t>(org.bones.size());
        out.write(reinterpret_cast<const char*>(&bCnt), sizeof(int32_t));
        if (bCnt > 0) out.write(reinterpret_cast<const char*>(org.bones.data()), bCnt * sizeof(SavedBoneBlueprint));
    }

    return out.good();
}

bool SimulationWorld::loadFromFile(const char* path) {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) return false;

    char magic[8];
    in.read(magic, 8);
    if (std::memcmp(magic, "EVOWRLD1", 8) != 0) return false;

    in.read(reinterpret_cast<char*>(&m_config), sizeof(WorldConfig));
    in.read(reinterpret_cast<char*>(&m_tickCounter), sizeof(uint64_t));
    in.read(reinterpret_cast<char*>(&m_globalTime), sizeof(float));

    int32_t cols, rows, pherC, protC;
    float cSize;
    in.read(reinterpret_cast<char*>(&cols), sizeof(int32_t));
    in.read(reinterpret_cast<char*>(&rows), sizeof(int32_t));
    in.read(reinterpret_cast<char*>(&cSize), sizeof(float));
    in.read(reinterpret_cast<char*>(&pherC), sizeof(int32_t));
    in.read(reinterpret_cast<char*>(&protC), sizeof(int32_t));
    m_grid.resize(cols, rows, cSize, pherC, protC);

    auto readVec = [&](std::vector<float>& v) {
        size_t sz = 0;
        in.read(reinterpret_cast<char*>(&sz), sizeof(size_t));
        v.resize(sz);
        if (sz > 0) in.read(reinterpret_cast<char*>(v.data()), sz * sizeof(float));
    };
    readVec(m_grid.organics);
    readVec(m_grid.calcium);
    readVec(m_grid.sodium);
    readVec(m_grid.oxygen);
    readVec(m_grid.nitrogen);
    readVec(m_grid.temperature);
    readVec(m_grid.pheromones);
    readVec(m_grid.proteins);
    readVec(m_grid.light);

    for (int i = 0; i < MAX_CELLS; ++i) m_cells[i].active = false;
    in.read(reinterpret_cast<char*>(&m_highWaterCell), sizeof(int32_t));
    in.read(reinterpret_cast<char*>(&m_activeCellCount), sizeof(int32_t));
    m_highWaterCell = std::clamp(m_highWaterCell, 0, MAX_CELLS);
    m_freeCellTop = 0;
    for (int i = 0; i < m_highWaterCell; ++i) {
        in.read(reinterpret_cast<char*>(&m_cells[i]), sizeof(Cell));
        if (!m_cells[i].active) m_freeCellStack[m_freeCellTop++] = i;
    }

    for (int i = 0; i < MAX_BONES; ++i) m_bones[i].active = false;
    in.read(reinterpret_cast<char*>(&m_highWaterBone), sizeof(int32_t));
    in.read(reinterpret_cast<char*>(&m_activeBoneCount), sizeof(int32_t));
    m_highWaterBone = std::clamp(m_highWaterBone, 0, MAX_BONES);
    m_freeBoneTop = 0;
    for (int i = 0; i < m_highWaterBone; ++i) {
        in.read(reinterpret_cast<char*>(&m_bones[i]), sizeof(BoneConstraint));
        if (!m_bones[i].active) m_freeBoneStack[m_freeBoneTop++] = i;
    }

    for (int i = 0; i < MAX_VIRUSES; ++i) m_viruses[i].active = false;
    in.read(reinterpret_cast<char*>(&m_activeVirusCount), sizeof(int32_t));
    m_activeVirusCount = std::clamp(m_activeVirusCount, 0, MAX_VIRUSES);
    for (int i = 0; i < m_activeVirusCount; ++i) {
        in.read(reinterpret_cast<char*>(&m_viruses[i]), sizeof(VirusParticle));
    }

    for (int i = 0; i < MAX_STRUCTURES; ++i) m_structures[i].active = false;
    in.read(reinterpret_cast<char*>(&m_highWaterStruct), sizeof(int32_t));
    m_highWaterStruct = std::clamp(m_highWaterStruct, 0, MAX_STRUCTURES);
    for (int i = 0; i < m_highWaterStruct; ++i) {
        in.read(reinterpret_cast<char*>(&m_structures[i]), sizeof(WorldStructure));
    }

    m_savedOrganisms.clear();
    int32_t orgCnt = 0;
    in.read(reinterpret_cast<char*>(&orgCnt), sizeof(int32_t));
    for (int o = 0; o < orgCnt; ++o) {
        SavedOrganism org;
        int32_t nLen = 0;
        in.read(reinterpret_cast<char*>(&nLen), sizeof(int32_t));
        if (nLen > 0) {
            org.name.resize(nLen);
            in.read(&org.name[0], nLen);
        }
        int32_t cCnt = 0;
        in.read(reinterpret_cast<char*>(&cCnt), sizeof(int32_t));
        if (cCnt > 0) {
            org.cells.resize(cCnt);
            in.read(reinterpret_cast<char*>(org.cells.data()), cCnt * sizeof(SavedCellBlueprint));
        }
        int32_t bCnt = 0;
        in.read(reinterpret_cast<char*>(&bCnt), sizeof(int32_t));
        if (bCnt > 0) {
            org.bones.resize(bCnt);
            in.read(reinterpret_cast<char*>(org.bones.data()), bCnt * sizeof(SavedBoneBlueprint));
        }
        m_savedOrganisms.push_back(org);
    }

    m_selectedCellId = -1;
    m_spatialCellSize = 45.0f;
    m_spatialCols = std::clamp(static_cast<int32_t>(m_config.worldWidth / m_spatialCellSize) + 1, 1, SPATIAL_MAX_DIM);
    m_spatialRows = std::clamp(static_cast<int32_t>(m_config.worldHeight / m_spatialCellSize) + 1, 1, SPATIAL_MAX_DIM);

    return in.good();
}
