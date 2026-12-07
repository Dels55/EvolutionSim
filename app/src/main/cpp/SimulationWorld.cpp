#include "SimulationWorld.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>

SimulationWorld::SimulationWorld() = default;
SimulationWorld::~SimulationWorld() = default;

void SimulationWorld::init(const WorldConfig& config) {
    m_config = config;
    int32_t cols = static_cast<int32_t>(m_config.worldWidth / m_config.gridCellSize);
    int32_t rows = static_cast<int32_t>(m_config.worldHeight / m_config.gridCellSize);
    if (cols < 1) cols = 1;
    if (rows < 1) rows = 1;
    m_grid.resize(cols, rows);

    m_activeCellCount = 0;
    m_activeBoneCount = 0;
    for (int i = 0; i < MAX_CELLS; ++i) m_cells[i].active = false;
    for (int i = 0; i < MAX_BONES; ++i) m_bones[i].active = false;

    m_tickCounter = 0;
    spawnTestOrganisms();
}

int32_t SimulationWorld::spawnCell(float x, float y, float radius, float r, float g, float b, int32_t orgId) {
    if (m_activeCellCount >= MAX_CELLS) return -1;
    int idx = m_activeCellCount++;
    Cell& c = m_cells[idx];
    c.active = true;
    c.id = idx;
    c.organismId = orgId;
    c.posX = x;
    c.posY = y;
    c.prevX = x;
    c.prevY = y;
    c.velX = 0.0f;
    c.velY = 0.0f;
    c.radius = radius;
    c.mass = radius * 0.1f;
    c.invMass = (c.mass > 0.0f) ? (1.0f / c.mass) : 0.0f;
    c.r = r; c.g = g; c.b = b; c.a = 1.0f;
    c.amoebaPhase = static_cast<float>(rand() % 100) * 0.1f;
    return idx;
}

int32_t SimulationWorld::spawnBone(int32_t cellA, int32_t cellB, BoneType type, float stiffness) {
    if (m_activeBoneCount >= MAX_BONES || cellA < 0 || cellB < 0) return -1;
    int idx = m_activeBoneCount++;
    BoneConstraint& b = m_bones[idx];
    b.active = true;
    b.cellA = cellA;
    b.cellB = cellB;
    b.type = type;
    b.stiffness = stiffness;

    float dx = m_cells[cellB].posX - m_cells[cellA].posX;
    float dy = m_cells[cellB].posY - m_cells[cellA].posY;
    b.restDistance = std::sqrt(dx * dx + dy * dy);
    return idx;
}

void SimulationWorld::spawnTestOrganisms() {
    // Создаем несколько тестовых многоклеточных организмов для демонстрации костей и деформаций
    float centerX = m_config.worldWidth * 0.5f;
    float centerY = m_config.worldHeight * 0.5f;

    // Организм 1: С жестким скелетом ("твёрдые кости")
    int32_t c1 = spawnCell(centerX - 60, centerY, 16.0f, 0.2f, 0.7f, 0.9f, 1);
    int32_t c2 = spawnCell(centerX - 20, centerY + 30, 16.0f, 0.2f, 0.7f, 0.9f, 1);
    int32_t c3 = spawnCell(centerX - 20, centerY - 30, 16.0f, 0.2f, 0.7f, 0.9f, 1);
    int32_t c4 = spawnCell(centerX + 20, centerY, 16.0f, 0.3f, 0.9f, 0.4f, 1);
    spawnBone(c1, c2, BoneType::HARD, 1.0f);
    spawnBone(c2, c4, BoneType::HARD, 1.0f);
    spawnBone(c4, c3, BoneType::HARD, 1.0f);
    spawnBone(c3, c1, BoneType::HARD, 1.0f);
    spawnBone(c2, c3, BoneType::HARD, 1.0f);

    // Организм 2: С мягкими пружинными костями (эластичный червь)
    int32_t prev = -1;
    for (int i = 0; i < 8; ++i) {
        int32_t curr = spawnCell(centerX + 150 + i * 28, centerY + (i % 2) * 20, 14.0f, 0.9f, 0.4f, 0.3f, 2);
        if (prev != -1) {
            spawnBone(prev, curr, BoneType::SOFT, 0.35f);
        }
        prev = curr;
    }
}

void SimulationWorld::updatePhysicsPBD(float dt) {
    float damping = 0.98f;
    float gravity = (m_config.mode == WorldMode::TERRARIUM) ? m_config.gravityY * 10.0f : 0.0f;

    // 1. Интеграция Верле
    for (int i = 0; i < m_activeCellCount; ++i) {
        Cell& c = m_cells[i];
        if (!c.active) continue;

        c.velX = (c.posX - c.prevX) * damping;
        c.velY = (c.posY - c.prevY) * damping;

        c.prevX = c.posX;
        c.prevY = c.posY;

        c.posX += c.velX + 0.0f * dt;
        c.posY += c.velY + gravity * dt * dt;

        // Амебоидное колебание формы
        c.amoebaPhase += dt * 3.0f;
        c.scaleX = 1.0f + 0.08f * std::sin(c.amoebaPhase);
        c.scaleY = 1.0f + 0.08f * std::cos(c.amoebaPhase);

        // Границы мира
        if (c.posX < c.radius) { c.posX = c.radius; c.prevX = c.posX + c.velX * 0.5f; }
        if (c.posX > m_config.worldWidth - c.radius) { c.posX = m_config.worldWidth - c.radius; c.prevX = c.posX + c.velX * 0.5f; }
        if (c.posY < c.radius) { c.posY = c.radius; c.prevY = c.posY + c.velY * 0.5f; }
        if (c.posY > m_config.worldHeight - c.radius) { c.posY = m_config.worldHeight - c.radius; c.prevY = c.posY + c.velY * 0.5f; }
    }

    // 2. Итерации разрешения связей и коллизий
    for (int iter = 0; iter < 4; ++iter) {
        solveConstraints();
        solveCollisions();
    }
}

void SimulationWorld::solveConstraints() {
    for (int i = 0; i < m_activeBoneCount; ++i) {
        BoneConstraint& b = m_bones[i];
        if (!b.active) continue;

        Cell& cA = m_cells[b.cellA];
        Cell& cB = m_cells[b.cellB];

        float dx = cB.posX - cA.posX;
        float dy = cB.posY - cA.posY;
        float dist = std::sqrt(dx * dx + dy * dy);
        if (dist < 0.0001f) continue;

        float delta = (dist - b.restDistance) / dist;
        float stiffness = (b.type == BoneType::HARD) ? 1.0f : b.stiffness;

        float factorA = cA.invMass / (cA.invMass + cB.invMass) * stiffness;
        float factorB = cB.invMass / (cA.invMass + cB.invMass) * stiffness;

        cA.posX += dx * delta * factorA;
        cA.posY += dy * delta * factorA;
        cB.posX -= dx * delta * factorB;
        cB.posY -= dy * delta * factorB;
    }
}

void SimulationWorld::solveCollisions() {
    for (int i = 0; i < m_activeCellCount; ++i) {
        Cell& cA = m_cells[i];
        if (!cA.active) continue;

        for (int j = i + 1; j < m_activeCellCount; ++j) {
            Cell& cB = m_cells[j];
            if (!cB.active) continue;

            float dx = cB.posX - cA.posX;
            float dy = cB.posY - cA.posY;
            float minDist = cA.radius + cB.radius;
            float distSq = dx * dx + dy * dy;

            if (distSq < minDist * minDist && distSq > 0.0001f) {
                float dist = std::sqrt(distSq);
                float overlap = (minDist - dist) / dist;

                float factorA = cA.invMass / (cA.invMass + cB.invMass);
                float factorB = cB.invMass / (cA.invMass + cB.invMass);

                cA.posX -= dx * overlap * 0.5f * factorA;
                cA.posY -= dy * overlap * 0.5f * factorA;
                cB.posX += dx * overlap * 0.5f * factorB;
                cB.posY += dy * overlap * 0.5f * factorB;
            }
        }
    }
}

void SimulationWorld::update(float fixedDeltaTime) {
    updatePhysicsPBD(fixedDeltaTime);
    m_tickCounter++;
}
