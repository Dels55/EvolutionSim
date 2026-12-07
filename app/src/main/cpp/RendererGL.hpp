#pragma once
#include "SimulationWorld.hpp"
#include <GLES3/gl3.h>
#include <vector>

class RendererGL {
public:
    RendererGL();
    void onSurfaceCreated();
    void onSurfaceChanged(int w, int h);
    void render(const SimulationWorld& world, bool vis, float zoom, float cx, float cy);
private:
    GLuint build(const char* v, const char* f);
    int m_w, m_h;
    GLuint m_cProg, m_cVao, m_cVbo, m_giVbo, m_ciVbo;
    std::vector<float> m_gB, m_cB;
};
