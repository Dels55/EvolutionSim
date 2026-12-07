#pragma once
#include "SimulationWorld.hpp"
#include <GLES3/gl3.h>
#include <vector>

class RendererGL {
public:
    RendererGL();
    void onSurfaceCreated();
    void onSurfaceChanged(int w, int h);
    void render(const SimulationWorld& world, bool vis, float zoom, float cx, float cy, int qPart, int qBloom);
private:
    GLuint buildProgram(const char* vs, const char* fs);
    int m_w, m_h;
    GLuint m_cellProg, m_partProg, m_cellVao, m_circleVbo, m_instGeomVbo, m_instColVbo, m_partVbo;
    std::vector<float> m_geomBuf, m_colBuf, m_partBuf;
};
