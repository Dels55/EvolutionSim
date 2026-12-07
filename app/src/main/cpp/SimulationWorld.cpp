#include "SimulationWorld.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>

SimulationWorld::SimulationWorld() = default;
SimulationWorld::~SimulationWorld() = default;

void SimulationWorld::init(const WorldConfig& config) {
    m_config = config;

    // Защита от переполнения памяти при экстремально малой цене деления и огромной карте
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
    for (int i = 0; i < MAX_CELLS; ++i) m_cells[i].active = false;

    m_freeBoneTop = 0;
    m_highWaterBone = 0;
    m_activeBoneCount = 0;
    for (int i = 0; i < MAX_BONES; ++i) m_bones[i].active = false;

    m_spatialCellSize = 45.0f;
    m_spatialCols = std::clamp(static_cast<int32_t>(m_config.worldWidth / m_spatialCellSize) + 1, 1, SPATIAL_MAX_DIM);
    m_spatialRows = std::clamp(static_cast<int32_t>(m_config.worldHeight / m_spatialCellSize) + 1, 1, SPATIAL_MAX_DIM);

    m_tickCounter = 0;
    spawnCollisionTest();
}

void SimulationWorld::setLightParams(float intensity, float diffusion, float angleDeg) {
    m_config.lightIntensity = intensity;
    m_config.lightDiffusion = diffusion;
    m_config.lightAngleDeg = angleDeg;
}

int32_t SimulationWorld::spawnCell(float x, float y, float radius, float hardness,
                                   float vx, float vy, float r, float g, float b, int32_t orgId) {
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
    c.posX = x;
    c.posY = y;
    c.prevX = x - vx * m_lastDt;
    c.prevY = y - vy * m_lastDt;
    c.velX = vx;
    c.velY = vy;
    c.radius = radius;
    c.hardness = std::clamp(hardness, 0.05f, 1.0f);
    c.mass = radius * (0.1f + c.hardness * 0.25f);
    c.invMass = (c.mass > 0.0f) ? (1.0f / c.mass) : 0.0f;

    c.organics = 12.0f;
    c.calcium = 1.0f + c.hardness * 15.0f;
    c.sodium = 2.0f;
    c.oxygen = 2.0f;
    c.nitrogen = 3.0f;
    c.proteinMass = 4.0f;

    c.r = r; c.g = g; c.b = b; c.a = 1.0f;
    c.amoebaPhase = static_cast<float>(idx * 17 % 100) * 0.1f;
    c.scaleX = 1.0f;
    c.scaleY = 1.0f;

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

void SimulationWorld::destroyCell(int32_t cellIdx) {
    if (cellIdx < 0 || cellIdx >= m_highWaterCell) return;
    Cell& c = m_cells[cellIdx];
    if (!c.active) return;

    // Выброс накопленных веществ клетки в сетку мира
    int32_t gIdx = m_grid.idx(c.posX, c.posY);
    m_grid.organics[gIdx] += c.organics * 0.4f;
    m_grid.calcium[gIdx] += c.calcium * 0.4f;
    m_grid.sodium[gIdx] += c.sodium * 0.4f;
    m_grid.nitrogen[gIdx] += c.nitrogen * 0.4f;
    if (m_grid.numProteins > 0) {
        size_t total = static_cast<size_t>(m_grid.cols) * m_grid.rows;
        int32_t protChannel = std::abs(c.organismId) % m_grid.numProteins;
        m_grid.proteins[protChannel * total + gIdx] += c.proteinMass * 0.5f;
    }

    c.active = false;
    m_freeCellStack[m_freeCellTop++] = cellIdx;
    m_activeCellCount--;

    // Деактивация костей, связанных с разрушенной клеткой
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

    // 1. Твердый "таран" (летит вправо с кальциевой броней hardness=0.95)
    int32_t h1 = spawnCell(cx - 280, cy, 18.0f, 0.95f, 220.0f, 0.0f, 0.85f, 0.92f, 1.0f, 10);
    int32_t h2 = spawnCell(cx - 310, cy + 25, 16.0f, 0.90f, 220.0f, 0.0f, 0.6f, 0.85f, 0.95f, 10);
    int32_t h3 = spawnCell(cx - 310, cy - 25, 16.0f, 0.90f, 220.0f, 0.0f, 0.6f, 0.85f, 0.95f, 10);
    spawnBone(h1, h2, BoneType::HARD, 1.0f);
    spawnBone(h1, h3, BoneType::HARD, 1.0f);
    spawnBone(h2, h3, BoneType::HARD, 1.0f);

    // 2. Мягкий организм (плывет навстречу влево, hardness=0.12)
    int32_t prev = -1;
    for (int i = 0; i < 6; ++i) {
        int32_t sc = spawnCell(cx + 80 + i * 28, cy + (i % 2 ? 15.0f : -15.0f),
                               15.0f, 0.12f, -90.0f, 0.0f, 0.95f, 0.4f, 0.35f, 11);
        if (prev != -1) spawnBone(prev, sc, BoneType::SOFT, 0.4f);
        prev = sc;
    }

    // 3. Два одинаковых по твердости средних организма на встречном курсе сверху/снизу
    int32_t m1 = spawnCell(cx, cy + 220, 16.0f, 0.45f, 0.0f, -180.0f, 0.3f, 0.9f, 0.5f, 12);
    int32_t m2 = spawnCell(cx, cy - 220, 16.0f, 0.45f, 0.0f, 180.0f, 0.4f, 0.85f, 0.4f, 13);
    (void)m1; (void)m2;
}

void SimulationWorld::updatePhysicsPBD(float dt) {
    if (dt <= 0.00001f) return;
    m_lastDt = dt;

    float damping = 0.992f;
    float gravity = (m_config.mode == WorldMode::TERRARIUM) ? m_config.gravityY * 15.0f : 0.0f;

    for (int i = 0; i < m_highWaterCell; ++i) {
        Cell& c = m_cells[i];
        if (!c.active) continue;

        float vx = (c.posX - c.prevX) * damping;
        float vy = (c.posY - c.prevY) * damping;

        c.prevX = c.posX;
        c.prevY = c.posY;

        c.posX += vx;
        c.posY += vy + gravity * dt * dt;

        // В режиме амебы мягкие клетки сильнее меняют форму, твердые почти статичны
        float deformAmp = (1.0f - c.hardness) * 0.12f;
        c.amoebaPhase += dt * 3.5f;
        c.scaleX = 1.0f + deformAmp * std::sin(c.amoebaPhase);
        c.scaleY = 1.0f + deformAmp * std::cos(c.amoebaPhase);

        if (c.posX < c.radius) { c.posX = c.radius; c.prevX = c.posX + vx * 0.6f; }
        if (c.posX > m_config.worldWidth - c.radius) { c.posX = m_config.worldWidth - c.radius; c.prevX = c.posX + vx * 0.6f; }
        if (c.posY < c.radius) { c.posY = c.radius; c.prevY = c.posY + vy * 0.6f; }
        if (c.posY > m_config.worldHeight - c.radius) { c.posY = m_config.worldHeight - c.radius; c.prevY = c.posY + vy * 0.6f; }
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
                    if (j > i && m_cells[j].active && m_cells[j].organismId != cA.organismId) {
                        Cell& cB = m_cells[j];
                        float dx = cB.posX - cA.posX;
                        float dy = cB.posY - cA.posY;
                        float minDist = cA.radius + cB.radius;
                        float distSq = dx * dx + dy * dy;

                        if (distSq < minDist * minDist && distSq > 0.0001f) {
                            float dist = std::sqrt(distSq);
                            float normX = dx / dist;
                            float normY = dy / dist;

                            // Проверка кинетической энергии удара
                            float vxA = (cA.posX - cA.prevX) * invDt;
                            float vyA = (cA.posY - cA.prevY) * invDt;
                            float vxB = (cB.posX - cB.prevX) * invDt;
                            float vyB = (cB.posY - cB.prevY) * invDt;

                            float relVelNormal = (vxB - vxA) * normX + (vyB - vyA) * normY;

                            bool destroyA = false;
                            bool destroyB = false;

                            if (relVelNormal < -40.0f) {
                                float impactSpeed = -relVelNormal;
                                float reducedMass = (cA.mass * cB.mass) / (cA.mass + cB.mass);
                                float impactEnergy = 0.5f * reducedMass * impactSpeed * impactSpeed;

                                float threshA = 1200.0f + cA.hardness * 28000.0f;
                                float threshB = 1200.0f + cB.hardness * 28000.0f;
                                float diff = cA.hardness - cB.hardness;

                                if (std::abs(diff) <= HARDNESS_EQUAL_EPS) {
                                    // Одинаковая твердость -> разрушаются обе при достаточном ударе
                                    float commonThresh = std::min(threshA, threshB);
                                    if (impactEnergy > commonThresh) {
                                        destroyA = true;
                                        destroyB = true;
                                    }
                                } else if (cA.hardness > cB.hardness) {
                                    // А тверже Б -> Б ломается, А ломается только при экстремальном ударе
                                    if (impactEnergy > threshB) destroyB = true;
                                    if (impactEnergy > threshA * 2.4f) destroyA = true;
                                } else {
                                    // Б тверже А -> А ломается, Б ломается только при экстремальном ударе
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
                                // Упругое раздвижение
                                float overlap = (minDist - dist) / dist;
                                float sumInv = cA.invMass + cB.invMass;
                                float factorA = cA.invMass / sumInv;
                                float factorB = cB.invMass / sumInv;

                                cA.posX -= dx * overlap * 0.5f * factorA;
                                cA.posY -= dy * overlap * 0.5f * factorA;
                                cB.posX += dx * overlap * 0.5f * factorB;
                                cB.posY += dy * overlap * 0.5f * factorB;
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

    // 1. Диффузия базовых веществ (каждый второй тик для максимальной скорости)
    if ((m_tickCounter & 1) == 0) {
        diffuseField(m_grid.organics.data(), diffRate, 0.9995f);
        diffuseField(m_grid.calcium.data(), diffRate * 0.6f, 0.9998f);
        diffuseField(m_grid.sodium.data(), diffRate * 0.8f, 0.9998f);
        diffuseField(m_grid.nitrogen.data(), diffRate * 0.9f, 0.9997f);
    } else {
        // Феромоны и белки рассеиваются поочередно
        int32_t phIdx = m_tickCounter % std::max(1, m_grid.numPheromones);
        diffuseField(&m_grid.pheromones[phIdx * total], diffRate * 1.1f, 0.995f);

        int32_t prIdx = m_tickCounter % std::max(1, m_grid.numProteins);
        diffuseField(&m_grid.proteins[prIdx * total], diffRate * 0.5f, 0.999f);
    }

    // 2. Обновление глобального поля света с тенями от клеток и диффузией света
    if ((m_tickCounter % 3) == 0) {
        float rad = m_config.lightAngleDeg * (3.14159265f / 180.0f);
        float dirX = std::cos(rad);
        float dirY = std::sin(rad);

        std::fill(m_grid.light.begin(), m_grid.light.end(), m_config.lightIntensity);

        // Клетки отбрасывают тень по направлению луча света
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

        // Диффузия света (рассеивание теней)
        if (m_config.lightDiffusion > 0.01f) {
            diffuseField(m_grid.light.data(), m_config.lightDiffusion * 0.2f, 1.0f);
        }
    }
}

void SimulationWorld::update(float fixedDeltaTime) {
    updatePhysicsPBD(fixedDeltaTime);
    updateSubstancesAndLight(fixedDeltaTime);
    m_tickCounter++;
}
