#include "RendererGL.hpp"
#include <cmath>
#include <algorithm>

static const char* CELL_VS = R"(#version 300 es
layout(location = 0) in vec2 aLocalPos;
layout(location = 1) in vec4 aGeom;  // x, y, r, hardness
layout(location = 2) in vec4 aColor; // r, g, b, a
uniform vec2 uScreenSize; uniform vec2 uCameraPos; uniform float uZoom;
out vec4 vColor; out vec2 vLocalPos; out float vHardness; out float vZoom;
void main() {
    vZoom = uZoom; vHardness = aGeom.w; vLocalPos = aLocalPos; vColor = aColor;
    vec2 worldPos = aLocalPos * aGeom.z + aGeom.xy;
    vec2 viewPos = (worldPos - uCameraPos) * uZoom;
    gl_Position = vec4((viewPos / uScreenSize) * 2.0, 0.0, 1.0);
})";

static const char* CELL_FS = R"(#version 300 es
precision mediump float;
in vec4 vColor; in vec2 vLocalPos; in float vHardness; in float vZoom;
uniform int uQuality; uniform int uGlow; out vec4 fragColor;
void main() {
    float d = length(vLocalPos);
    if (d > 1.0) discard;
    vec3 col = vColor.rgb;
    // LOD 2: Органеллы (Ядро и Хлоропласты)
    if (vZoom > 0.8) {
        float nuc = length(vLocalPos - vec2(0.2, 0.1));
        if (nuc < 0.25) col *= 0.6; // Ядро
        if (vZoom > 1.5) { // LOD 3: Хлоропласты
            float chl = length(mod(vLocalPos * 4.0, 1.0) - 0.5);
            if (chl < 0.2 && d < 0.8) col = mix(col, vec3(0.1, 0.4, 0.1), 0.5);
        }
    }
    // Обводка мембраны
    float edge = smoothstep(1.0, 0.9, d);
    float glow = (uGlow > 0) ? pow(1.0-d, 3.0) * (uGlow == 2 ? 0.6 : 0.3) : 0.0;
    fragColor = vec4(col + glow, edge * vColor.a);
})";

static const char* PARTICLE_VS = R"(#version 300 es
layout(location = 0) in vec4 aData; // x, y, type, size
uniform vec2 uScreenSize; uniform vec2 uCameraPos; uniform float uZoom;
out vec3 vCol; out float vAlpha;
void main() {
    vAlpha = smoothstep(0.5, 1.0, uZoom);
    if (aData.z == 0.0) vCol = vec3(0.2, 0.8, 0.3); // Органика
    else if (aData.z == 1.0) vCol = vec3(0.9, 0.9, 0.9); // Кальций
    else vCol = vec3(0.4, 0.6, 1.0); // Белки
    vec2 viewPos = (aData.xy - uCameraPos) * uZoom;
    gl_Position = vec4((viewPos / uScreenSize) * 2.0, 0.0, 1.0);
    gl_PointSize = aData.w * uZoom;
})";

static const char* PARTICLE_FS = R"(#version 300 es
precision mediump float;
in vec3 vCol; in float vAlpha; out vec4 fragColor;
void main() {
    if (length(gl_PointCoord - 0.5) > 0.5) discard;
    fragColor = vec4(vCol, vAlpha * 0.6);
})";

RendererGL::RendererGL() = default;
RendererGL::~RendererGL() = default;

void RendererGL::onSurfaceCreated() {
    m_cellProgram = buildProgram(CELL_VS, CELL_FS);
    m_partProgram = buildProgram(PARTICLE_VS, PARTICLE_FS);
    // ... (код инициализации буферов из Этапа 3 остается)
    glGenBuffers(1, &m_partVbo);
}

void RendererGL::render(const SimulationWorld& world, bool visualMode, float zoomLevel, float camX, float camY) {
    if (!visualMode) { glClearColor(0,0,0,1); glClear(GL_COLOR_BUFFER_BIT); return; }
    glClearColor(0.02f, 0.04f, 0.07f, 1.0f); glClear(GL_COLOR_BUFFER_BIT);

    // Отрисовка взвеси (частиц веществ) при приближении
    if (zoomLevel > 0.5f) {
        m_partData.clear();
        const auto& grid = world.getGrid();
        for(int i=0; i<grid.organics.size(); ++i) {
            if (grid.organics[i] > 0.1f) {
                float wx = (i % grid.cols) * grid.cellSize;
                float wy = (i / grid.cols) * grid.cellSize;
                m_partData.push_back(wx); m_partData.push_back(wy);
                m_partData.push_back(0.0f); m_partData.push_back(4.0f);
            }
        }
        glUseProgram(m_partProgram);
        glUniform2f(glGetUniformLocation(m_partProgram, "uScreenSize"), m_viewportWidth, m_viewportHeight);
        glUniform2f(glGetUniformLocation(m_partProgram, "uCameraPos"), camX, camY);
        glUniform1f(glGetUniformLocation(m_partProgram, "uZoom"), zoomLevel);
        glBindBuffer(GL_ARRAY_BUFFER, m_partVbo);
        glBufferData(GL_ARRAY_BUFFER, m_partData.size()*4, m_partData.data(), GL_STREAM_DRAW);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0,4,GL_FLOAT,0,0,0);
        glDrawArrays(GL_POINTS, 0, m_partData.size()/4);
    }
    // ... (Отрисовка клеток через Instanced Rendering)
}
