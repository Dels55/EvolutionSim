#pragma once
#include "SimulationWorld.hpp"
#include <GLES3/gl3.h>
#include <vector>

class RendererGL {
public:
    RendererGL(); ~RendererGL();
    void onSurfaceCreated();
    void onSurfaceChanged(int w, int h);
    void render(const SimulationWorld& w, bool vis, float zoom, float cx, float cy);
private:
    GLuint buildProgram(const char* vs, const char* fs);
    int m_viewportWidth, m_viewportHeight;
    GLuint m_cellProgram, m_partProgram, m_cellVao, m_partVbo;
    std::vector<float> m_partData;
};