#include "RendererGL.hpp"
#include <vector>
#include <cmath>

static const char* VERTEX_SHADER = R"(#version 300 es
layout(location = 0) in vec2 aPosition;
uniform vec2 uTranslation;
uniform vec2 uScale;
uniform vec2 uScreenSize;
uniform vec2 uCameraPos;
uniform float uZoom;

void main() {
    vec2 worldPos = (aPosition * uScale) + uTranslation;
    vec2 viewPos = (worldPos - uCameraPos) * uZoom;
    vec2 ndcPos = (viewPos / uScreenSize) * 2.0;
    gl_Position = vec4(ndcPos, 0.0, 1.0);
}
)";

static const char* FRAGMENT_SHADER = R"(#version 300 es
precision mediump float;
uniform vec4 uColor;
out vec4 fragColor;

void main() {
    fragColor = uColor;
}
)";

RendererGL::RendererGL() = default;
RendererGL::~RendererGL() = default;

static GLuint compileShader(GLenum type, const char* src) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);
    return shader;
}

void RendererGL::onSurfaceCreated() {
    GLuint vs = compileShader(GL_VERTEX_SHADER, VERTEX_SHADER);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, FRAGMENT_SHADER);
    m_shaderProgram = glCreateProgram();
    glAttachShader(m_shaderProgram, vs);
    glAttachShader(m_shaderProgram, fs);
    glLinkProgram(m_shaderProgram);

    // Создаем круг для рендеринга клеток
    std::vector<float> circleVertices;
    int segments = 24;
    circleVertices.push_back(0.0f);
    circleVertices.push_back(0.0f);
    for (int i = 0; i <= segments; ++i) {
        float theta = i * 2.0f * 3.14159265f / segments;
        circleVertices.push_back(std::cos(theta));
        circleVertices.push_back(std::sin(theta));
    }

    glGenBuffers(1, &m_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, circleVertices.size() * sizeof(float), circleVertices.data(), GL_STATIC_DRAW);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void RendererGL::onSurfaceChanged(int width, int height) {
    m_viewportWidth = width;
    m_viewportHeight = height;
    glViewport(0, 0, width, height);
}

void RendererGL::drawCircle(float x, float y, float r, float red, float green, float blue, float scaleX, float scaleY, float camX, float camY, float zoom) {
    glUseProgram(m_shaderProgram);

    GLint uTrans = glGetUniformLocation(m_shaderProgram, "uTranslation");
    GLint uScale = glGetUniformLocation(m_shaderProgram, "uScale");
    GLint uScreen = glGetUniformLocation(m_shaderProgram, "uScreenSize");
    GLint uCam = glGetUniformLocation(m_shaderProgram, "uCameraPos");
    GLint uZoom = glGetUniformLocation(m_shaderProgram, "uZoom");
    GLint uColor = glGetUniformLocation(m_shaderProgram, "uColor");

    glUniform2f(uTrans, x, y);
    glUniform2f(uScale, r * scaleX, r * scaleY);
    glUniform2f(uScreen, m_viewportWidth, m_viewportHeight);
    glUniform2f(uCam, camX, camY);
    glUniform1f(uZoom, zoom);
    glUniform4f(uColor, red, green, blue, 1.0f);

    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, 0);

    glDrawArrays(GL_TRIANGLE_FAN, 0, 26);
}

void RendererGL::render(const SimulationWorld& world, bool visualMode, float zoomLevel, float camX, float camY) {
    if (visualMode) {
        glClearColor(0.04f, 0.08f, 0.15f, 1.0f);
    } else {
        glClearColor(0.02f, 0.02f, 0.02f, 1.0f);
    }
    glClear(GL_COLOR_BUFFER_BIT);

    const Cell* cells = world.getCells();
    int count = world.getCellCount();

    // Отрисовка клеток
    for (int i = 0; i < count; ++i) {
        if (!cells[i].active) continue;
        drawCircle(cells[i].posX, cells[i].posY, cells[i].radius,
                   cells[i].r, cells[i].g, cells[i].b,
                   cells[i].scaleX, cells[i].scaleY,
                   camX, camY, zoomLevel);
    }
}
