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

    GLuint m_shaderProgram = 0;
    GLuint m_lineShaderProgram = 0;
    GLuint m_vbo = 0;
    GLuint m_lineVbo = 0;

    void drawCircle(float x, float y, float r, float red, float green, float blue, float scaleX, float scaleY, float camX, float camY, float zoom);
    void drawLine(float x1, float y1, float x2, float y2, float r, float g, float b, float camX, float camY, float zoom);
};
