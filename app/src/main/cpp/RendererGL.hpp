#pragma once
#include "SimulationWorld.hpp"
#include <GLES3/gl3.h>
#include <vector>

class RendererGL {
public:
    RendererGL();
    ~RendererGL();

    void onSurfaceCreated();
    void onSurfaceChanged(int width, int height);
    void setQuality(int32_t particles, int32_t effects, int32_t glow);
    void render(const SimulationWorld& world, bool visualMode, float zoomLevel, float camX, float camY);

private:
    int m_viewportWidth = 0;
    int m_viewportHeight = 0;

    int32_t m_qualityParticles = 1;
    int32_t m_qualityEffects = 1;
    int32_t m_qualityGlow = 1;

    GLuint m_cellProgram = 0;
    GLuint m_cellVao = 0;
    GLuint m_circleVbo = 0;
    GLuint m_instanceGeomVbo = 0;
    GLuint m_instanceColorVbo = 0;

    GLuint m_lineProgram = 0;
    GLuint m_lineVao = 0;
    GLuint m_lineVbo = 0;

    GLuint m_gridProgram = 0;
    GLuint m_gridVao = 0;
    GLuint m_gridVbo = 0;
    GLuint m_gridTexture = 0;
    int32_t m_texCols = 0;
    int32_t m_texRows = 0;

    GLuint m_partProgram = 0;
    GLuint m_partVao = 0;
    GLuint m_partVbo = 0;

    std::vector<float> m_geomBuffer;
    std::vector<float> m_colorBuffer;
    std::vector<float> m_structGeomBuffer;
    std::vector<float> m_structColorBuffer;
    std::vector<float> m_radGeomBuffer;
    std::vector<float> m_radColorBuffer;
    std::vector<float> m_lineBuffer;
    std::vector<float> m_partBuffer;
    std::vector<uint8_t> m_texPixels;
};
