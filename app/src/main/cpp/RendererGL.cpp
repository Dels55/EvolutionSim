#include "RendererGL.hpp"

RendererGL::RendererGL() = default;
RendererGL::~RendererGL() = default;

void RendererGL::onSurfaceCreated() {
    glClearColor(0.04f, 0.07f, 0.12f, 1.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void RendererGL::onSurfaceChanged(int width, int height) {
    m_viewportWidth = width;
    m_viewportHeight = height;
    glViewport(0, 0, width, height);
}

void RendererGL::render(const SimulationWorld& world, bool visualMode, float zoomLevel, float camX, float camY) {
    if (visualMode) {
        glClearColor(0.04f, 0.08f, 0.15f, 1.0f);
    } else {
        glClearColor(0.02f, 0.02f, 0.02f, 1.0f);
    }
    glClear(GL_COLOR_BUFFER_BIT);
}
