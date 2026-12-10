#include "RendererGL.hpp"
#include <cmath>
#include <algorithm>

static const char* CELL_VS = R"(#version 300 es
layout(location = 0) in vec2 aLocalPos;
layout(location = 1) in vec4 aGeom;
layout(location = 2) in vec4 aColor;

uniform vec2 uScreenSize;
uniform vec2 uCameraPos;
uniform float uZoom;

out vec4 vColor;
out vec2 vLocalPos;
out float vZoom;
out float vSelected;

void main() {
    vec2 worldPos = aLocalPos * aGeom.zw + aGeom.xy;
    vec2 viewPos = (worldPos - uCameraPos) * uZoom;
    vec2 ndcPos = (viewPos / uScreenSize) * 2.0;
    gl_Position = vec4(ndcPos, 0.0, 1.0);
    vColor = vec4(aColor.rgb, abs(aColor.a));
    vLocalPos = aLocalPos;
    vZoom = uZoom;
    vSelected = (aColor.a < 0.0) ? 1.0 : 0.0;
}
)";

static const char* CELL_FS = R"(#version 300 es
precision mediump float;
in vec4 vColor;
in vec2 vLocalPos;
in float vZoom;
in float vSelected;

uniform int uEffects;
uniform int uGlow;

out vec4 fragColor;

void main() {
    float d = length(vLocalPos);
    if (d > 1.0) discard;

    vec3 col = vColor.rgb;
    float alpha = (1.0 - smoothstep(0.92, 1.0, d)) * vColor.a;

    if (vSelected > 0.5) {
        if (d > 0.72 && d < 0.96) {
            col = vec3(1.0, 0.85, 0.2);
            alpha = 1.0;
        }
    }

    if (d > 0.84 && vSelected <= 0.5 && uEffects >= 0) {
        col = mix(col, col * 1.25 + vec3(0.08), 0.5);
    }

    if (vZoom > 0.85 && uEffects >= 1 && vSelected <= 0.5) {
        float nucDist = length(vLocalPos - vec2(0.18, 0.12));
        if (nucDist < 0.24) {
            col = mix(col, col * 0.42 + vec3(0.05, 0.02, 0.12), 0.75);
        }
        float orgA = length(vLocalPos - vec2(-0.32, 0.22));
        float orgB = length(vLocalPos - vec2(-0.18, -0.35));
        if (orgA < 0.12 || orgB < 0.11) {
            col = mix(col, vec3(0.15, 0.55, 0.25), 0.45);
        }
    }

    if (vZoom > 2.2 && uEffects >= 2 && vSelected <= 0.5) {
        float gran = length(mod(vLocalPos * 5.0, 1.0) - vec2(0.5));
        if (gran < 0.16 && d < 0.78) {
            col += vec3(0.08, 0.10, 0.06);
        }
        float pore = sin(atan(vLocalPos.y, vLocalPos.x) * 16.0);
        if (d > 0.86 && pore > 0.6) {
            col *= 0.82;
        }
    }

    if (uGlow == 1) {
        float rim = smoothstep(0.6, 1.0, d);
        col += vColor.rgb * rim * 0.25;
    } else if (uGlow >= 2) {
        float glowFactor = pow(max(0.0, 1.0 - d * 0.85), 2.5);
        col += vColor.rgb * glowFactor * 0.45;
    }

    fragColor = vec4(col, alpha);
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

static const char* LINE_FS = R"(#version 300 es
precision mediump float;
in vec4 vColor;
out vec4 fragColor;
void main() {
    fragColor = vColor;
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

static const char* PART_VS = R"(#version 300 es
layout(location = 0) in vec4 aPosTypeSize;
layout(location = 1) in float aBright;

uniform vec2 uScreenSize;
uniform vec2 uCameraPos;
uniform float uZoom;

out vec3 vColor;
out float vAlpha;

void main() {
    vec2 viewPos = (aPosTypeSize.xy - uCameraPos) * uZoom;
    vec2 ndcPos = (viewPos / uScreenSize) * 2.0;
    gl_Position = vec4(ndcPos, 0.0, 1.0);
    gl_PointSize = clamp(aPosTypeSize.w * uZoom, 2.0, 16.0);

    int t = int(aPosTypeSize.z + 0.5);
    vec3 baseCol = vec3(0.3, 0.85, 0.45);
    if (t == 1) baseCol = vec3(0.85, 0.90, 0.96);
    else if (t == 2) baseCol = vec3(0.95, 0.80, 0.35);
    else if (t == 3) baseCol = vec3(0.35, 0.78, 0.95);
    else if (t == 4) baseCol = vec3(0.75, 0.45, 0.95);
    else if (t == 9) baseCol = vec3(1.0, 0.25, 0.25);

    vColor = clamp(baseCol * aBright, 0.0, 1.0);
    vAlpha = (t == 9) ? 0.95 : clamp((uZoom - 0.55) * 1.1, 0.0, 0.75);
}
)";

static const char* PART_FS = R"(#version 300 es
precision mediump float;
in vec3 vColor;
in float vAlpha;
out vec4 fragColor;

void main() {
    float d = length(gl_PointCoord - vec2(0.5));
    if (d > 0.5) discard;
    float edge = 1.0 - smoothstep(0.25, 0.5, d);
    fragColor = vec4(vColor, vAlpha * edge);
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

void RendererGL::setQuality(int32_t particles, int32_t effects, int32_t glow) {
    m_qualityParticles = std::clamp(particles, 0, 2);
    m_qualityEffects = std::clamp(effects, 0, 2);
    m_qualityGlow = std::clamp(glow, 0, 2);
}

void RendererGL::onSurfaceCreated() {
    m_cellProgram = buildProgram(CELL_VS, CELL_FS);
    m_lineProgram = buildProgram(LINE_VS, LINE_FS);
    m_gridProgram = buildProgram(GRID_VS, GRID_FS);
    m_partProgram = buildProgram(PART_VS, PART_FS);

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

    glGenVertexArrays(1, &m_lineVao);
    glBindVertexArray(m_lineVao);
    glGenBuffers(1, &m_lineVbo);
    glBindBuffer(GL_ARRAY_BUFFER, m_lineVbo);
    glBufferData(GL_ARRAY_BUFFER, MAX_BONES * 12 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(2 * sizeof(float)));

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

    glGenVertexArrays(1, &m_partVao);
    glBindVertexArray(m_partVao);
    glGenBuffers(1, &m_partVbo);
    glBindBuffer(GL_ARRAY_BUFFER, m_partVbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(4 * sizeof(float)));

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

static inline uint32_t quickHash(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}

void RendererGL::render(const SimulationWorld& world, bool visualMode, float zoomLevel, float camX, float camY) {
    if (!visualMode) {
        glClearColor(0.01f, 0.01f, 0.01f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        return;
    }

    glClearColor(0.03f, 0.05f, 0.09f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    const WorldConfig& cfg = world.getConfig();
    const SubstanceGrid& grid = world.getGrid();

    // 1. Сетка веществ и температуры
    if (grid.cols > 0 && grid.rows > 0) {
        size_t total = static_cast<size_t>(grid.cols) * grid.rows;
        m_texPixels.resize(total * 4);

        for (size_t i = 0; i < total; ++i) {
            float l = std::clamp(grid.light[i], 0.1f, 1.5f);
            float org = std::tanh(grid.organics[i] * 0.05f);
            float calc = std::tanh(grid.calcium[i] * 0.05f);
            float prot = (grid.numProteins > 0) ? std::tanh(grid.proteins[i] * 0.08f) : 0.0f;
            float pher = (grid.numPheromones > 0) ? std::tanh(grid.pheromones[i] * 0.08f) : 0.0f;
            float temp = grid.temperature[i];

            float heatTint = std::clamp((temp - 25.0f) / 60.0f, 0.0f, 0.5f);
            float coldTint = std::clamp((15.0f - temp) / 15.0f, 0.0f, 0.4f);

            float r = (0.04f + prot * 0.6f + calc * 0.3f + pher * 0.25f + heatTint) * l;
            float g = (0.07f + org * 0.60f + calc * 0.25f + pher * 0.15f) * l;
            float b = (0.14f + calc * 0.5f + prot * 0.3f + coldTint) * l;

            m_texPixels[i * 4 + 0] = static_cast<uint8_t>(std::clamp(r, 0.0f, 0.92f) * 255.0f);
            m_texPixels[i * 4 + 1] = static_cast<uint8_t>(std::clamp(g, 0.0f, 0.92f) * 255.0f);
            m_texPixels[i * 4 + 2] = static_cast<uint8_t>(std::clamp(b, 0.0f, 0.92f) * 255.0f);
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
        glUniform2f(glGetUniformLocation(m_gridProgram, "uScreenSize"), static_cast<float>(m_viewportWidth), static_cast<float>(m_viewportHeight));
        glUniform2f(glGetUniformLocation(m_gridProgram, "uCameraPos"), camX, camY);
        glUniform1f(glGetUniformLocation(m_gridProgram, "uZoom"), zoomLevel);
        glBindVertexArray(m_gridVao);
        glDrawArrays(GL_TRIANGLES, 0, 6);
    }

    // 1.5 Радиоактивные очаги (свечение под клетками)
    const WorldStructure* structs = world.getStructures();
    int32_t maxStruct = world.getMaxUsedStructureIndex();
    m_radGeomBuffer.clear();
    m_radColorBuffer.clear();
    m_structGeomBuffer.clear();
    m_structColorBuffer.clear();
    int32_t radCount = 0;
    int32_t solidStructCount = 0;

    for (int i = 0; i < maxStruct; ++i) {
        const WorldStructure& s = structs[i];
        if (!s.active) continue;
        if (s.type == StructureType::RADIOACTIVE) {
            float currPower = s.radPower;
            if (s.halfLife > 0.01f) {
                currPower *= std::pow(0.5f, s.age / s.halfLife);
            }
            float intensity = std::clamp(currPower * 0.4f, 0.25f, 1.0f);
            m_radGeomBuffer.push_back(s.posX);
            m_radGeomBuffer.push_back(s.posY);
            m_radGeomBuffer.push_back(s.radius * 2.0f);
            m_radGeomBuffer.push_back(s.radius * 2.0f);
            m_radColorBuffer.push_back(0.35f);
            m_radColorBuffer.push_back(1.0f);
            m_radColorBuffer.push_back(0.15f);
            m_radColorBuffer.push_back(intensity * 0.45f);
            radCount++;
        } else {
            m_structGeomBuffer.push_back(s.posX);
            m_structGeomBuffer.push_back(s.posY);
            m_structGeomBuffer.push_back(s.radius);
            m_structGeomBuffer.push_back(s.radius);
            if (s.type == StructureType::WALL) {
                m_structColorBuffer.push_back(0.32f);
                m_structColorBuffer.push_back(0.35f);
                m_structColorBuffer.push_back(0.40f);
                m_structColorBuffer.push_back(1.0f);
            } else { // MOVABLE
                m_structColorBuffer.push_back(0.65f);
                m_structColorBuffer.push_back(0.48f);
                m_structColorBuffer.push_back(0.28f);
                m_structColorBuffer.push_back(1.0f);
            }
            solidStructCount++;
        }
    }

    if (radCount > 0) {
        glUseProgram(m_cellProgram);
        glUniform2f(glGetUniformLocation(m_cellProgram, "uScreenSize"), static_cast<float>(m_viewportWidth), static_cast<float>(m_viewportHeight));
        glUniform2f(glGetUniformLocation(m_cellProgram, "uCameraPos"), camX, camY);
        glUniform1f(glGetUniformLocation(m_cellProgram, "uZoom"), zoomLevel);
        glUniform1i(glGetUniformLocation(m_cellProgram, "uEffects"), 0);
        glUniform1i(glGetUniformLocation(m_cellProgram, "uGlow"), 2);

        glBindVertexArray(m_cellVao);
        glBindBuffer(GL_ARRAY_BUFFER, m_instanceGeomVbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, m_radGeomBuffer.size() * sizeof(float), m_radGeomBuffer.data());
        glBindBuffer(GL_ARRAY_BUFFER, m_instanceColorVbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, m_radColorBuffer.size() * sizeof(float), m_radColorBuffer.data());
        glDrawArraysInstanced(GL_TRIANGLE_FAN, 0, 26, radCount);
    }

    // 2. Частицы взвеси и вирусы
    if (m_viewportWidth > 0 && m_viewportHeight > 0) {
        m_partBuffer.clear();
        float halfW = (m_viewportWidth * 0.5f) / zoomLevel;
        float halfH = (m_viewportHeight * 0.5f) / zoomLevel;

        const VirusParticle* viruses = world.getViruses();
        for (int i = 0; i < MAX_VIRUSES; ++i) {
            if (viruses[i].active) {
                m_partBuffer.push_back(viruses[i].posX);
                m_partBuffer.push_back(viruses[i].posY);
                m_partBuffer.push_back(9.0f);
                m_partBuffer.push_back(6.0f);
                m_partBuffer.push_back(1.0f);
            }
        }

        if (zoomLevel > 0.55f && grid.cols > 0 && grid.rows > 0) {
            int32_t minX = std::clamp(static_cast<int32_t>((camX - halfW) / grid.cellSize), 0, grid.cols - 1);
            int32_t maxX = std::clamp(static_cast<int32_t>((camX + halfW) / grid.cellSize), 0, grid.cols - 1);
            int32_t minY = std::clamp(static_cast<int32_t>((camY - halfH) / grid.cellSize), 0, grid.rows - 1);
            int32_t maxY = std::clamp(static_cast<int32_t>((camY + halfH) / grid.cellSize), 0, grid.rows - 1);

            float threshold = (zoomLevel > 2.2f) ? 0.04f : 0.10f;
            int32_t maxPerCell = (m_qualityParticles == 0) ? 1 : ((m_qualityParticles == 1) ? 3 : 5);
            if (zoomLevel < 1.2f) maxPerCell = std::min(maxPerCell, 2);

            size_t total = static_cast<size_t>(grid.cols) * grid.rows;
            for (int32_t gy = minY; gy <= maxY; ++gy) {
                for (int32_t gx = minX; gx <= maxX; ++gx) {
                    size_t idx = static_cast<size_t>(gy) * grid.cols + gx;
                    float org = grid.organics[idx];
                    float calc = grid.calcium[idx];
                    float sod = grid.sodium[idx];
                    float nit = grid.nitrogen[idx];
                    float prot = (grid.numProteins > 0 && idx < total) ? grid.proteins[idx] : 0.0f;

                    float maxVal = std::max({org, calc, sod, nit, prot});
                    if (maxVal < threshold) continue;

                    int32_t pType = 0;
                    if (calc > org && calc >= sod && calc >= nit && calc >= prot) pType = 1;
                    else if (sod > org && sod >= calc && sod >= nit && sod >= prot) pType = 2;
                    else if (nit > org && nit >= calc && nit >= sod && nit >= prot) pType = 3;
                    else if (prot > org && prot >= calc && prot >= sod && prot >= nit) pType = 4;

                    int32_t count = std::clamp(static_cast<int32_t>(maxVal * 4.0f), 1, maxPerCell);
                    for (int32_t k = 0; k < count; ++k) {
                        uint32_t h1 = quickHash(static_cast<uint32_t>(idx * 31 + k * 7 + pType));
                        uint32_t h2 = quickHash(h1 ^ 0x9e3779b9U);
                        float ox = (static_cast<float>(h1 & 0xFF) / 255.0f) * grid.cellSize;
                        float oy = (static_cast<float>((h1 >> 8) & 0xFF) / 255.0f) * grid.cellSize;
                        float bright = 0.90f + (static_cast<float>(h2 & 0xFF) / 255.0f) * 0.20f;
                        float size = 2.6f + (static_cast<float>((h2 >> 8) & 0xFF) / 255.0f) * 2.4f;

                        m_partBuffer.push_back(gx * grid.cellSize + ox);
                        m_partBuffer.push_back(gy * grid.cellSize + oy);
                        m_partBuffer.push_back(static_cast<float>(pType));
                        m_partBuffer.push_back(size);
                        m_partBuffer.push_back(bright);
                    }
                }
            }
        }

        int32_t partCount = static_cast<int32_t>(m_partBuffer.size() / 5);
        if (partCount > 0) {
            glUseProgram(m_partProgram);
            glUniform2f(glGetUniformLocation(m_partProgram, "uScreenSize"), static_cast<float>(m_viewportWidth), static_cast<float>(m_viewportHeight));
            glUniform2f(glGetUniformLocation(m_partProgram, "uCameraPos"), camX, camY);
            glUniform1f(glGetUniformLocation(m_partProgram, "uZoom"), zoomLevel);

            glBindVertexArray(m_partVao);
            glBindBuffer(GL_ARRAY_BUFFER, m_partVbo);
            glBufferData(GL_ARRAY_BUFFER, m_partBuffer.size() * sizeof(float), m_partBuffer.data(), GL_STREAM_DRAW);
            glDrawArrays(GL_POINTS, 0, partCount);
        }
    }

    // 3. Кости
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
        glUniform2f(glGetUniformLocation(m_lineProgram, "uScreenSize"), static_cast<float>(m_viewportWidth), static_cast<float>(m_viewportHeight));
        glUniform2f(glGetUniformLocation(m_lineProgram, "uCameraPos"), camX, camY);
        glUniform1f(glGetUniformLocation(m_lineProgram, "uZoom"), zoomLevel);

        glBindVertexArray(m_lineVao);
        glBindBuffer(GL_ARRAY_BUFFER, m_lineVbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, m_lineBuffer.size() * sizeof(float), m_lineBuffer.data());
        glDrawArrays(GL_LINES, 0, lineVertexCount);
    }

    // 4. Стены и подвижные структуры
    if (solidStructCount > 0) {
        glUseProgram(m_cellProgram);
        glUniform2f(glGetUniformLocation(m_cellProgram, "uScreenSize"), static_cast<float>(m_viewportWidth), static_cast<float>(m_viewportHeight));
        glUniform2f(glGetUniformLocation(m_cellProgram, "uCameraPos"), camX, camY);
        glUniform1f(glGetUniformLocation(m_cellProgram, "uZoom"), zoomLevel);
        glUniform1i(glGetUniformLocation(m_cellProgram, "uEffects"), 0);
        glUniform1i(glGetUniformLocation(m_cellProgram, "uGlow"), 0);

        glBindVertexArray(m_cellVao);
        glBindBuffer(GL_ARRAY_BUFFER, m_instanceGeomVbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, m_structGeomBuffer.size() * sizeof(float), m_structGeomBuffer.data());
        glBindBuffer(GL_ARRAY_BUFFER, m_instanceColorVbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, m_structColorBuffer.size() * sizeof(float), m_structColorBuffer.data());
        glDrawArraysInstanced(GL_TRIANGLE_FAN, 0, 26, solidStructCount);
    }

    // 5. Клетки
    int32_t maxCell = world.getMaxUsedCellIndex();
    int32_t selectedId = world.getSelectedCellId();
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
        m_colorBuffer.push_back((i == selectedId) ? -c.a : c.a);
        instanceCount++;
    }

    if (instanceCount > 0) {
        glUseProgram(m_cellProgram);
        glUniform2f(glGetUniformLocation(m_cellProgram, "uScreenSize"), static_cast<float>(m_viewportWidth), static_cast<float>(m_viewportHeight));
        glUniform2f(glGetUniformLocation(m_cellProgram, "uCameraPos"), camX, camY);
        glUniform1f(glGetUniformLocation(m_cellProgram, "uZoom"), zoomLevel);
        glUniform1i(glGetUniformLocation(m_cellProgram, "uEffects"), m_qualityEffects);
        glUniform1i(glGetUniformLocation(m_cellProgram, "uGlow"), m_qualityGlow);

        glBindVertexArray(m_cellVao);
        glBindBuffer(GL_ARRAY_BUFFER, m_instanceGeomVbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, m_geomBuffer.size() * sizeof(float), m_geomBuffer.data());

        glBindBuffer(GL_ARRAY_BUFFER, m_instanceColorVbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, m_colorBuffer.size() * sizeof(float), m_colorBuffer.data());

        glDrawArraysInstanced(GL_TRIANGLE_FAN, 0, 26, instanceCount);
    }

    glBindVertexArray(0);
}
