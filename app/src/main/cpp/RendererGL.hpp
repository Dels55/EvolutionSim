#pragma once
#include "SimulationWorld.hpp"
#include <GLES3/gl3.h>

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
};
