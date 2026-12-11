#pragma once
#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <random>
#include <string>

constexpr int32_t MAX_CELLS = 10000;
constexpr int32_t MAX_BONES = 20000;
constexpr int32_t MAX_VIRUSES = 2000;
constexpr int32_t MAX_STRUCTURES = 3000;
constexpr int32_t SPATIAL_MAX_DIM = 200;
constexpr int32_t SPATIAL_BUCKETS = SPATIAL_MAX_DIM * SPATIAL_MAX_DIM;

constexpr int BRAIN_INPUTS = 8;
constexpr int BRAIN_HIDDEN = 6;
constexpr int BRAIN_OUTPUTS = 6;

enum class WorldMode : int32_t {
    PETRI_DISH = 0,
    TERRARIUM  = 1
};

enum class BoneType : int32_t {
    HARD = 0,
    SOFT = 1
};

enum class CellSpecialization : int32_t {
    METABOLIC_ARMORED = 0,
    FLAGELLUM         = 1,
    SENSOR            = 2,
    PREDATOR          = 3
};

enum class StructureType : int32_t {
    WALL        = 0,
    MOVABLE     = 1,
    RADIOACTIVE = 2
};

enum class BrushTool : int32_t {
    NONE             = 0,
    ORGANICS         = 1,
    CALCIUM          = 2,
    SODIUM           = 3,
    OXYGEN           = 4,
    NITROGEN         = 5,
    PHEROMONE        = 6,
    PROTEIN          = 7,
    TEMP_HEAT        = 8,
    TEMP_COOL        = 9,
    CELL_ERASER      = 10,
    WALL             = 11,
    MOVABLE_STRUCT   = 12,
    RADIOACTIVE      = 13,
    STRUCTURE_ERASER = 14
};

struct CellBrain {
    float w1[BRAIN_INPUTS * BRAIN_HIDDEN];
    float w2[BRAIN_HIDDEN * BRAIN_OUTPUTS];
    float hidden[BRAIN_HIDDEN];
    float outputs[BRAIN_OUTPUTS];

    void initRandom(std::mt19937& rng) {
        std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
        for (int i = 0; i < BRAIN_INPUTS * BRAIN_HIDDEN; ++i) w1[i] = dist(rng);
        for (int i = 0; i < BRAIN_HIDDEN * BRAIN_OUTPUTS; ++i) w2[i] = dist(rng);
    }

    void mutate(std::mt19937& rng, float rate = 0.08f, float amplitude = 0.35f) {
        std::uniform_real_distribution<float> chance(0.0f, 1.0f);
        std::uniform_real_distribution<float> delta(-amplitude, amplitude);
        for (int i = 0; i < BRAIN_INPUTS * BRAIN_HIDDEN; ++i) {
            if (chance(rng) < rate) w1[i] = std::clamp(w1[i] + delta(rng), -2.0f, 2.0f);
        }
        for (int i = 0; i < BRAIN_HIDDEN * BRAIN_OUTPUTS; ++i) {
            if (chance(rng) < rate) w2[i] = std::clamp(w2[i] + delta(rng), -2.0f, 2.0f);
        }
    }

    void evaluate(const float* inputs) {
        for (int h = 0; h < BRAIN_HIDDEN; ++h) {
            float sum = 0.0f;
            for (int i = 0; i < BRAIN_INPUTS; ++i) {
                sum += inputs[i] * w1[i * BRAIN_HIDDEN + h];
            }
            hidden[h] = std::tanh(sum);
        }
        for (int o = 0; o < BRAIN_OUTPUTS; ++o) {
            float sum = 0.0f;
            for (int h = 0; h < BRAIN_HIDDEN; ++h) {
                sum += hidden[h] * w2[h * BRAIN_OUTPUTS + o];
            }
            outputs[o] = std::tanh(sum);
        }
    }
};

struct Cell {
    bool active = false;
    int32_t id = -1;
    int32_t organismId = -1;
    int32_t generation = 1;
    CellSpecialization spec = CellSpecialization::METABOLIC_ARMORED;

    float posX = 0.0f;
    float posY = 0.0f;
    float prevX = 0.0f;
    float prevY = 0.0f;
    float angle = 0.0f;

    float radius = 12.0f;
    float mass = 1.0f;
    float invMass = 1.0f;
    float hardness = 0.2f;

    float atp = 35.0f;
    float maxAtp = 90.0f;
    float age = 0.0f;

    float photoRatio = 0.5f;
    float absorbRatio = 0.5f;
    float toxinLevel = 0.0f;
    float mutationMod = 0.0f; // от -0.5 до +0.5 к шансу мутации

    // Направление деления / отпочкования (в радианах относительно тела)
    float divisionAngle = 0.0f;
    bool detachChild = true;

    float viralLoad = 0.0f;

    float organics = 5.0f;
    float calcium = 1.0f;
    float sodium = 1.0f;
    float oxygen = 2.0f;
    float nitrogen = 2.0f;
    float proteinMass = 2.0f;

    float r = 0.2f, g = 0.8f, b = 0.4f, a = 1.0f;
    float amoebaPhase = 0.0f;
    float scaleX = 1.0f;
    float scaleY = 1.0f;

    CellBrain brain;
};

struct BoneConstraint {
    bool active = false;
    int32_t cellA = -1;
    int32_t cellB = -1;
    float restDistance = 24.0f;
    float stiffness = 0.8f;
    BoneType type = BoneType::HARD;
};

struct VirusParticle {
    bool active = false;
    float posX = 0.0f;
    float posY = 0.0f;
    float velX = 0.0f;
    float velY = 0.0f;
    float life = 0.0f;
    float geneSnippet[4];
};

struct WorldStructure {
    bool active = false;
    StructureType type = StructureType::WALL;
    float posX = 0.0f;
    float posY = 0.0f;
    float prevX = 0.0f;
    float prevY = 0.0f;
    float radius = 25.0f;
    float mass = 20.0f;
    float invMass = 0.0f;
    float radPower = 1.0f;
    float halfLife = 0.0f;
    float age = 0.0f;
};

struct SavedCellBlueprint {
    float relX;
    float relY;
    float radius;
    float hardness;
    float photoRatio;
    float toxinLevel;
    float mutationMod;
    float divisionAngle;
    bool detachChild;
    float r, g, b;
    int32_t spec;
    CellBrain brain;
};

struct SavedBoneBlueprint {
    int32_t idxA;
    int32_t idxB;
    int32_t type;
    float stiffness;
};

struct SavedOrganism {
    std::string name;
    std::vector<SavedCellBlueprint> cells;
    std::vector<SavedBoneBlueprint> bones;
};

struct WorldConfig {
    float worldWidth = 3000.0f;
    float worldHeight = 2000.0f;
    float gridCellSize = 25.0f;
    int32_t maxCellsPerOrganism = 64;
    int32_t numPheromones = 3;
    int32_t numProteins = 3;
    WorldMode mode = WorldMode::PETRI_DISH;
    bool enableProkaryotes = true;
    bool enableViruses = true;
    float gravityY = -9.81f;

    float lightIntensity = 1.0f;
    float lightDiffusion = 0.35f;
    float lightAngleDeg = 270.0f;

    // Климатический цикл
    bool enableClimateCycle = false;
    float climateMinTemp = 10.0f;
    float climateMaxTemp = 45.0f;
    float climatePeriodSec = 120.0f;
};

struct SubstanceGrid {
    int32_t cols = 0;
    int32_t rows = 0;
    float cellSize = 25.0f;
    int32_t numPheromones = 3;
    int32_t numProteins = 3;

    std::vector<float> organics;
    std::vector<float> calcium;
    std::vector<float> sodium;
    std::vector<float> oxygen;
    std::vector<float> nitrogen;
    std::vector<float> temperature;

    std::vector<float> pheromones;
    std::vector<float> proteins;
    std::vector<float> light;
    std::vector<float> tempBuffer;

    void resize(int32_t c, int32_t r, float size, int32_t pherCount, int32_t protCount) {
        cols = c;
        rows = r;
        cellSize = size;
        numPheromones = pherCount;
        numProteins = protCount;
        size_t total = static_cast<size_t>(c) * r;

        organics.assign(total, 0.04f);
        calcium.assign(total, 0.04f);
        sodium.assign(total, 0.04f);
        oxygen.assign(total, 0.6f);
        nitrogen.assign(total, 0.2f);
        temperature.assign(total, 20.0f);

        pheromones.assign(total * pherCount, 0.0f);
        proteins.assign(total * protCount, 0.0f);
        light.assign(total, 1.0f);
        tempBuffer.assign(total, 0.0f);
    }

    inline int32_t idx(float worldX, float worldY) const {
        int32_t cx = static_cast<int32_t>(worldX / cellSize);
        int32_t cy = static_cast<int32_t>(worldY / cellSize);
        if (cx < 0) cx = 0;
        if (cx >= cols) cx = cols - 1;
        if (cy < 0) cy = 0;
        if (cy >= rows) cy = rows - 1;
        return cy * cols + cx;
    }
};

class SimulationWorld {
public:
    SimulationWorld();
    ~SimulationWorld();

    void init(const WorldConfig& config);
    void update(float fixedDeltaTime);
    void setLightParams(float intensity, float diffusion, float angleDeg);
    void setClimateParams(bool enabled, float minT, float maxT, float period);
    void spawnCollisionTest();
    void seedRandomPopulation(int count);

    int32_t selectCellAt(float x, float y);
    int32_t getSelectedCellId() const { return m_selectedCellId; }
    void setSelectedCellId(int32_t id) { m_selectedCellId = id; }

    const Cell* getCells() const { return m_cells; }
    int32_t getMaxUsedCellIndex() const { return m_highWaterCell; }
    int32_t getActiveCellCount() const { return m_activeCellCount; }

    const BoneConstraint* getBones() const { return m_bones; }
    int32_t getMaxUsedBoneIndex() const { return m_highWaterBone; }
    int32_t getActiveBoneCount() const { return m_activeBoneCount; }

    const VirusParticle* getViruses() const { return m_viruses; }
    int32_t getActiveVirusCount() const { return m_activeVirusCount; }

    const WorldStructure* getStructures() const { return m_structures; }
    int32_t getMaxUsedStructureIndex() const { return m_highWaterStruct; }

    const WorldConfig& getConfig() const { return m_config; }
    const SubstanceGrid& getGrid() const { return m_grid; }
    uint64_t getCurrentTick() const { return m_tickCounter; }
    float getGlobalTime() const { return m_globalTime; }

    int32_t spawnCell(float x, float y, float radius, float hardness,
                      float vx, float vy, float r, float g, float b, int32_t orgId,
                      CellSpecialization spec = CellSpecialization::METABOLIC_ARMORED);
    int32_t spawnBone(int32_t cellA, int32_t cellB, BoneType type, float stiffness);
    void destroyCell(int32_t cellIdx);
    int32_t divideCell(int32_t parentIdx);
    void spawnVirus(float x, float y, float vx, float vy, const float* geneSnippet);
    void triggerOutbreak();

    void applyBrush(int32_t toolId, float x, float y, float radius, float amount,
                    int32_t channelIdx, float mass, float radPower, float halfLife);
    int32_t spawnStructure(StructureType type, float x, float y, float radius, float mass, float radPower, float halfLife);

    int32_t saveOrganismFromCell(int32_t cellId, const char* name);
    int32_t registerCustomOrganism(const char* name, const float* cellProps, int32_t cellCount,
                                   const int32_t* boneProps, int32_t boneCount);
    bool deleteSavedOrganism(int32_t idx);
    bool spawnSavedOrganism(int32_t blueprintIdx, float atX, float atY);
    int32_t getSavedOrganismsCount() const { return static_cast<int32_t>(m_savedOrganisms.size()); }
    const std::vector<SavedOrganism>& getSavedOrganisms() const { return m_savedOrganisms; }

    bool saveToFile(const char* path) const;
    bool loadFromFile(const char* path);

    void getEcosystemStats(int32_t& outMetabolic, int32_t& outFlagellum, int32_t& outSensor, int32_t& outPredator,
                           float& outAvgAge, int32_t& outMaxGen) const;

private:
    WorldConfig m_config;
    SubstanceGrid m_grid;
    uint64_t m_tickCounter = 0;
    float m_globalTime = 0.0f;
    std::mt19937 m_rng{42};
    int32_t m_selectedCellId = -1;

    Cell m_cells[MAX_CELLS];
    int32_t m_freeCellStack[MAX_CELLS];
    int32_t m_freeCellTop = 0;
    int32_t m_highWaterCell = 0;
    int32_t m_activeCellCount = 0;

    BoneConstraint m_bones[MAX_BONES];
    int32_t m_freeBoneStack[MAX_BONES];
    int32_t m_freeBoneTop = 0;
    int32_t m_highWaterBone = 0;
    int32_t m_activeBoneCount = 0;

    VirusParticle m_viruses[MAX_VIRUSES];
    int32_t m_activeVirusCount = 0;

    WorldStructure m_structures[MAX_STRUCTURES];
    int32_t m_highWaterStruct = 0;

    std::vector<SavedOrganism> m_savedOrganisms;

    int32_t m_spatialHead[SPATIAL_BUCKETS];
    int32_t m_spatialNext[MAX_CELLS];
    int32_t m_spatialCols = 1;
    int32_t m_spatialRows = 1;
    float m_spatialCellSize = 40.0f;

    float m_lastDt = 1.0f / 60.0f;

    void updatePhysicsPBD(float dt);
    void solveConstraints();
    void buildSpatialGrid();
    void solveCollisions(float dt);
    void solveStructureCollisions();
    void updateStructuresAndRadiation(float dt);
    void updateSubstancesAndLight(float dt);
    void updateBiologyAndBrains(float dt);
    void updateViruses(float dt);
    void diffuseField(float* data, float rate, float decay);
    void diffuseTemperature(float rate);
    int32_t getOrganismCellCount(int32_t orgId) const;
};
