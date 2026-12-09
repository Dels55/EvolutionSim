#include "SimulationWorld.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>

SimulationWorld::SimulationWorld() = default;
SimulationWorld::~SimulationWorld() = default;

void SimulationWorld::init(const WorldConfig& config) {
    m_config = config;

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
            spawnVirus(dx(m_rng), dy(m_rng), 12.0f * std::cos(i * 0.8f), 12.0f * std::sin(i * 0.8f), snip);
        }
    }
}

void SimulationWorld::setLightParams(float intensity, float diffusion, float angleDeg) {
    m_config.lightIntensity = intensity;
    m_config.lightDiffusion = diffusion;
    m_config.lightAngleDeg = angleDeg;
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
            v.life = 22.0f;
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
        spawnVirus(cx, cy, std::cos(ang) * 55.0f, std::sin(ang) * 55.0f, snip);
    }
}

int32_t SimulationWorld::divideCell(int32_t parentIdx, bool attachWithBone) {
    if (parentIdx < 0 || parentIdx >= m_highWaterCell || !m_cells[parentIdx].active) return -1;
    Cell& p = m_cells[parentIdx];
    if (p.atp < 48.0f) return -1;

    float offsetDist = p.radius * 2.1f;
    float daughterX = p.posX + std::cos(p.angle) * offsetDist;
    float daughterY = p.posY + std::sin(p.angle) * offsetDist;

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
    d.brain.mutate(m_rng, 0.08f);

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

    if (attachWithBone && getOrganismCellCount(p.organismId) < m_config.maxCellsPerOrganism) {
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
            float vx = std::cos(ang) * 45.0f;
            float vy = std::sin(ang) * 45.0f;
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

bool SimulationWorld::spawnSavedOrganism(int32_t blueprintIdx, float atX, float atY) {
    if (blueprintIdx < 0 || blueprintIdx >= static_cast<int32_t>(m_savedOrganisms.size())) return false;
    const SavedOrganism& org = m_savedOrganisms[blueprintIdx];

    int32_t newOrgId = 20000 + static_cast<int32_t>(m_tickCounter % 50000);
    std::vector<int32_t> spawnedIndices;

    for (const auto& b : org.cells) {
        float x = atX + b.relX;
        float y = atY + b.relY;
        int32_t idx = spawnCell(x, y, b.radius, b.hardness, 0.0f, 0.0f, b.r, b.g, b.b, newOrgId, static_cast<CellSpecialization>(b.spec));
        if (idx != -1) {
            m_cells[idx].photoRatio = b.photoRatio;
            m_cells[idx].toxinLevel = b.toxinLevel;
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

    // Спонтанное появление вируса при высокой плотности популяции
    if ((m_tickCounter % 450) == 0 && m_activeCellCount > 80 && m_activeVirusCount < 250) {
        std::uniform_int_distribution<int32_t> distIdx(0, std::max(0, m_highWaterCell - 1));
        for (int tries = 0; tries < 10; ++tries) {
            int32_t ci = distIdx(m_rng);
            if (m_cells[ci].active) {
                float snip[4] = { m_cells[ci].brain.w1[0], -m_cells[ci].brain.w1[1], 0.5f, -0.4f };
                spawnVirus(m_cells[ci].posX, m_cells[ci].posY, 30.0f, 30.0f, snip);
                break;
            }
        }
    }

    for (int i = 0; i < MAX_VIRUSES; ++i) {
        VirusParticle& v = m_viruses[i];
        if (!v.active) continue;

        v.life -= dt;
        if (v.life <= 0.0f) {
            v.active = false;
            m_activeVirusCount--;
            continue;
        }

        v.posX += v.velX * dt;
        v.posY += v.velY * dt;
        v.velX *= 0.98f;
        v.velY *= 0.98f;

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

void SimulationWorld::updateBiologyAndBrains(float dt) {
    for (int i = 0; i < m_highWaterCell; ++i) {
        Cell& c = m_cells[i];
        if (!c.active) continue;

        c.age += dt;
        int32_t gIdx = m_grid.idx(c.posX, c.posY);
        float localLight = m_grid.light[gIdx];
        float localOrg = m_grid.organics[gIdx];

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
        float baseCost = (0.30f + c.radius * 0.02f + c.hardness * 0.55f + specCost + toxinCost) * dt;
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
        float attachMode = c.brain.outputs[3];

        c.angle += turn;
        float moveCost = (thrust * 0.015f) * dt;
        if (c.atp > moveCost) {
            c.atp -= moveCost;
            c.posX += std::cos(c.angle) * thrust * dt;
            c.posY += std::sin(c.angle) * thrust * dt;
        }

        if ((divideTrigger > 0.5f || c.atp > c.maxAtp * 0.88f) && c.atp > 60.0f) {
            divideCell(i, attachMode > 0.0f);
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

    for (int iter = 0; iter < 3; ++iter) {
        solveConstraints();
        buildSpatialGrid();
        solveCollisions(dt);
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

void SimulationWorld::updateSubstancesAndLight(float dt) {
    size_t total = static_cast<size_t>(m_grid.cols) * m_grid.rows;
    if (total == 0) return;

    float diffRate = std::clamp(dt * 3.0f, 0.01f, 0.18f);

    if ((m_tickCounter & 1) == 0) {
        diffuseField(m_grid.organics.data(), diffRate, 0.9995f);
        diffuseField(m_grid.calcium.data(), diffRate * 0.6f, 0.9998f);
        diffuseField(m_grid.sodium.data(), diffRate * 0.8f, 0.9998f);
        diffuseField(m_grid.nitrogen.data(), diffRate * 0.9f, 0.9997f);
    } else {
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
    updateViruses(fixedDeltaTime);
    m_tickCounter++;
}
