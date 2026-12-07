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
    void render(const SimulationWorld& world, bool visualMode, float zoomLevel, float camX, float camY);

private:
    int m_viewportWidth = 0;
    int m_viewportHeight = 0;

    // Шейдер инстансированных клеток (LOD 1)
    GLuint m_cellProgram = 0;
    GLuint m_cellVao = 0;
    GLuint m_circleVbo = 0;
    GLuint m_instanceGeomVbo = 0;
    GLuint m_instanceColorVbo = 0;

    // Шейдер связей/костей
    GLuint m_lineProgram = 0;
    GLuint m_lineVao = 0;
    GLuint m_lineVbo = 0;

    // Шейдер сетки веществ и света
    GLuint m_gridProgram = 0;
    GLuint m_gridVao = 0;
    GLuint m_gridVbo = 0;
    GLuint m_gridTexture = 0;
    int32_t m_texCols = 0;
    int32_t m_texRows = 0;

    std::vector<float> m_geomBuffer;
    std::vector<float> m_colorBuffer;
    std::vector<float> m_lineBuffer;
    std::vector<uint8_t> m_texPixels;
};
