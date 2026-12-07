#include "RendererGL.hpp"
#include <cmath>
#include <algorithm>

static const char* CELL_VS = R"(#version 300 es
layout(location = 0) in vec2 aLocalPos;
layout(location = 1) in vec4 aGeom;  // x, y, rx, ry
layout(location = 2) in vec4 aColor; // r, g, b, a

uniform vec2 uScreenSize;
uniform vec2 uCameraPos;
uniform float uZoom;

out vec4 vColor;

void main() {
    vec2 worldPos = aLocalPos * aGeom.zw + aGeom.xy;
    vec2 viewPos = (worldPos - uCameraPos) * uZoom;
    vec2 ndcPos = (viewPos / uScreenSize) * 2.0;
    gl_Position = vec4(ndcPos, 0.0, 1.0);
    vColor = aColor;
}
)";

static const char* CELL_FS = R"(#version 300 es
precision mediump float;
in vec4 vColor;
out vec4 fragColor;
void main() {
    fragColor = vColor;
}
)";

static const char* LINE_VS = R"(#version 300 es
layout(location = 0) in vec2 aWorldPos;
layout(location = 1) in vec4 aColor;

uniform vec2 uScreenSize;
uniform vec2 uCameraPos;
uniform float uZoom;

out vec4 vColor;

void main() {
    vec2 viewPos = (aWorldPos - uCameraPos) * uZoom;
    vec2 ndcPos = (viewPos / uScreenSize) * 2.0;
    gl_Position = vec4(ndcPos, 0.0, 1.0);
    vColor = aColor;
}
)";

static const char* GRID_VS = R"(#version 300 es
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aTexCoord;

uniform vec2 uWorldSize;
uniform vec2 uScreenSize;
uniform vec2 uCameraPos;
uniform float uZoom;

out vec2 vTexCoord;

void main() {
    vec2 worldPos = aPos * uWorldSize;
    vec2 viewPos = (worldPos - uCameraPos) * uZoom;
    vec2 ndcPos = (viewPos / uScreenSize) * 2.0;
    gl_Position = vec4(ndcPos, 0.0, 1.0);
    vTexCoord = aTexCoord;
}
)";

static const char* GRID_FS = R"(#version 300 es
precision mediump float;
in vec2 vTexCoord;
uniform sampler2D uGridTex;
out vec4 fragColor;
void main() {
    fragColor = texture(uGridTex, vTexCoord);
}
)";

RendererGL::RendererGL() = default;
RendererGL::~RendererGL() = default;

static GLuint buildProgram(const char* vsSrc, const char* fsSrc) {
    auto compile = [](GLenum type, const char* src) {
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        return s;
    };
    GLuint vs = compile(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = compile(GL_FRAGMENT_SHADER, fsSrc);
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}

void RendererGL::onSurfaceCreated() {
    m_cellProgram = buildProgram(CELL_VS, CELL_FS);
    m_lineProgram = buildProgram(LINE_VS, CELL_FS);
    m_gridProgram = buildProgram(GRID_VS, GRID_FS);

    // 1. Инстансированные клетки
    std::vector<float> circle;
    circle.push_back(0.0f);
    circle.push_back(0.0f);
    const int segs = 24;
    for (int i = 0; i <= segs; ++i) {
        float t = i * 2.0f * 3.14159265f / segs;
        circle.push_back(std::cos(t));
        circle.push_back(std::sin(t));
    }

    glGenVertexArrays(1, &m_cellVao);
    glBindVertexArray(m_cellVao);

    glGenBuffers(1, &m_circleVbo);
    glBindBuffer(GL_ARRAY_BUFFER, m_circleVbo);
    glBufferData(GL_ARRAY_BUFFER, circle.size() * sizeof(float), circle.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);

    glGenBuffers(1, &m_instanceGeomVbo);
    glBindBuffer(GL_ARRAY_BUFFER, m_instanceGeomVbo);
    glBufferData(GL_ARRAY_BUFFER, MAX_CELLS * 4 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 0, nullptr);
    glVertexAttribDivisor(1, 1);

    glGenBuffers(1, &m_instanceColorVbo);
    glBindBuffer(GL_ARRAY_BUFFER, m_instanceColorVbo);
    glBufferData(GL_ARRAY_BUFFER, MAX_CELLS * 4 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 0, nullptr);
    glVertexAttribDivisor(2, 1);

    // 2. Линии костей
    glGenVertexArrays(1, &m_lineVao);
    glBindVertexArray(m_lineVao);
    glGenBuffers(1, &m_lineVbo);
    glBindBuffer(GL_ARRAY_BUFFER, m_lineVbo);
    glBufferData(GL_ARRAY_BUFFER, MAX_BONES * 12 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(2 * sizeof(float)));

    // 3. Квад для сетки веществ
    float quad[] = {
        0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 0.0f, 1.0f, 0.0f,
        1.0f, 1.0f, 1.0f, 1.0f,
        0.0f, 0.0f, 0.0f, 0.0f,
        1.0f, 1.0f, 1.0f, 1.0f,
        0.0f, 1.0f, 0.0f, 1.0f
    };
    glGenVertexArrays(1, &m_gridVao);
    glBindVertexArray(m_gridVao);
    glGenBuffers(1, &m_gridVbo);
    glBindBuffer(GL_ARRAY_BUFFER, m_gridVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));

    glGenTextures(1, &m_gridTexture);
    glBindTexture(GL_TEXTURE_2D, m_gridTexture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    m_texCols = 0;
    m_texRows = 0;

    glBindVertexArray(0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void RendererGL::onSurfaceChanged(int width, int height) {
    m_viewportWidth = width;
    m_viewportHeight = height;
    glViewport(0, 0, width, height);
}

void RendererGL::render(const SimulationWorld& world, bool visualMode, float zoomLevel, float camX, float camY) {
    if (!visualMode) {
        // Технический режим: полное скрытие всех частиц, фона и эффектов (макс. скорость)
        glClearColor(0.01f, 0.01f, 0.01f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        return;
    }

    glClearColor(0.03f, 0.05f, 0.09f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    const WorldConfig& cfg = world.getConfig();
    const SubstanceGrid& grid = world.getGrid();

    // 1. Отрисовка сетки веществ и освещения (1 Draw Call)
    if (grid.cols > 0 && grid.rows > 0) {
        size_t total = static_cast<size_t>(grid.cols) * grid.rows;
        m_texPixels.resize(total * 4);

        for (size_t i = 0; i < total; ++i) {
            float l = std::clamp(grid.light[i], 0.1f, 1.5f);
            float org = std::clamp(grid.organics[i] * 0.15f, 0.0f, 1.0f);
            float calc = std::clamp(grid.calcium[i] * 0.15f, 0.0f, 1.0f);
            float prot = (grid.numProteins > 0) ? std::clamp(grid.proteins[i] * 0.25f, 0.0f, 1.0f) : 0.0f;

            float r = (0.04f + prot * 0.7f + calc * 0.3f) * l;
            float g = (0.07f + org * 0.65f + calc * 0.35f) * l;
            float b = (0.14f + calc * 0.6f + prot * 0.3f) * l;

            m_texPixels[i * 4 + 0] = static_cast<uint8_t>(std::clamp(r, 0.0f, 1.0f) * 255.0f);
            m_texPixels[i * 4 + 1] = static_cast<uint8_t>(std::clamp(g, 0.0f, 1.0f) * 255.0f);
            m_texPixels[i * 4 + 2] = static_cast<uint8_t>(std::clamp(b, 0.0f, 1.0f) * 255.0f);
            m_texPixels[i * 4 + 3] = 255;
        }

        glBindTexture(GL_TEXTURE_2D, m_gridTexture);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        if (m_texCols != grid.cols || m_texRows != grid.rows) {
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, grid.cols, grid.rows, 0, GL_RGBA, GL_UNSIGNED_BYTE, m_texPixels.data());
            m_texCols = grid.cols;
            m_texRows = grid.rows;
        } else {
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, grid.cols, grid.rows, GL_RGBA, GL_UNSIGNED_BYTE, m_texPixels.data());
        }

        glUseProgram(m_gridProgram);
        glUniform2f(glGetUniformLocation(m_gridProgram, "uWorldSize"), cfg.worldWidth, cfg.worldHeight);
        glUniform2f(glGetUniformLocation(m_gridProgram, "uScreenSize"), m_viewportWidth, m_viewportHeight);
        glUniform2f(glGetUniformLocation(m_gridProgram, "uCameraPos"), camX, camY);
        glUniform1f(glGetUniformLocation(m_gridProgram, "uZoom"), zoomLevel);
        glBindVertexArray(m_gridVao);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }

    // 2. Отрисовка костей (1 Draw Call)
    const Cell* cells = world.getCells();
    const BoneConstraint* bones = world.getBones();
    int32_t maxBone = world.getMaxUsedBoneIndex();
    m_lineBuffer.clear();

    for (int i = 0; i < maxBone; ++i) {
        const BoneConstraint& b = bones[i];
        if (!b.active) continue;
        const Cell& a = cells[b.cellA];
        const Cell& c = cells[b.cellB];
        if (!a.active || !c.active) continue;

        float br = (b.type == BoneType::HARD) ? 0.7f : 1.0f;
        float bg = (b.type == BoneType::HARD) ? 0.95f : 0.6f;
        float bb = (b.type == BoneType::HARD) ? 1.0f : 0.3f;

        m_lineBuffer.push_back(a.posX); m_lineBuffer.push_back(a.posY);
        m_lineBuffer.push_back(br); m_lineBuffer.push_back(bg); m_lineBuffer.push_back(bb); m_lineBuffer.push_back(0.85f);

        m_lineBuffer.push_back(c.posX); m_lineBuffer.push_back(c.posY);
        m_lineBuffer.push_back(br); m_lineBuffer.push_back(bg); m_lineBuffer.push_back(bb); m_lineBuffer.push_back(0.85f);
    }

    int32_t lineVertexCount = static_cast<int32_t>(m_lineBuffer.size() / 6);
    if (lineVertexCount > 0) {
        glLineWidth(3.0f);
        glUseProgram(m_lineProgram);
        glUniform2f(glGetUniformLocation(m_lineProgram, "uScreenSize"), m_viewportWidth, m_viewportHeight);
        glUniform2f(glGetUniformLocation(m_lineProgram, "uCameraPos"), camX, camY);
        glUniform1f(glGetUniformLocation(m_lineProgram, "uZoom"), zoomLevel);

        glBindVertexArray(m_lineVao);
        glBindBuffer(GL_ARRAY_BUFFER, m_lineVbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, m_lineBuffer.size() * sizeof(float), m_lineBuffer.data());
        glDrawArrays(GL_LINES, 0, lineVertexCount);
    }

    // 3. Отрисовка клеток через Instanced Rendering (1 Draw Call)
    int32_t maxCell = world.getMaxUsedCellIndex();
    m_geomBuffer.clear();
    m_colorBuffer.clear();
    int32_t instanceCount = 0;

    for (int i = 0; i < maxCell; ++i) {
        const Cell& c = cells[i];
        if (!c.active) continue;

        m_geomBuffer.push_back(c.posX);
        m_geomBuffer.push_back(c.posY);
        m_geomBuffer.push_back(c.radius * c.scaleX);
        m_geomBuffer.push_back(c.radius * c.scaleY);

        m_colorBuffer.push_back(c.r);
        m_colorBuffer.push_back(c.g);
        m_colorBuffer.push_back(c.b);
        m_colorBuffer.push_back(c.a);
        instanceCount++;
    }

    if (instanceCount > 0) {
        glUseProgram(m_cellProgram);
        glUniform2f(glGetUniformLocation(m_cellProgram, "uScreenSize"), m_viewportWidth, m_viewportHeight);
        glUniform2f(glGetUniformLocation(m_cellProgram, "uCameraPos"), camX, camY);
        glUniform1f(glGetUniformLocation(m_cellProgram, "uZoom"), zoomLevel);

        glBindVertexArray(m_cellVao);
        glBindBuffer(GL_ARRAY_BUFFER, m_instanceGeomVbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, m_geomBuffer.size() * sizeof(float), m_geomBuffer.data());

        glBindBuffer(GL_ARRAY_BUFFER, m_instanceColorVbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, m_colorBuffer.size() * sizeof(float), m_colorBuffer.data());

        glDrawArraysInstanced(GL_TRIANGLE_FAN, 0, 26, instanceCount);
    }

    glBindVertexArray(0);
}
