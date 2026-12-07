#include "RendererGL.hpp"

static const char* VS_CELL = R"(#version 300 es
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aGeom;
layout(location = 2) in vec4 aCol;
uniform vec2 uScreen; uniform vec2 uCam; uniform float uZoom;
out vec4 vCol; out vec2 vLP; out float vZ;
void main() {
    vCol = aCol; vLP = aPos; vZ = uZoom;
    vec2 p = (aPos * aGeom.z + aGeom.xy - uCam) * uZoom;
    gl_Position = vec4(p / uScreen * 2.0, 0.0, 1.0);
})";

static const char* FS_CELL = R"(#version 300 es
precision mediump float;
in vec4 vCol; in vec2 vLP; in float vZ;
uniform int uBloom; out vec4 fCol;
void main() {
    float d = length(vLP); if(d > 1.0) discard;
    vec3 c = vCol.rgb;
    if(vZ > 0.8) { // LOD 2
       if(length(vLP - vec2(0.25)) < 0.2) c *= 0.4; // Ядро
       if(vZ > 2.2) c += sin(vLP.x * 40.0) * 0.04; // LOD 3
    }
    fCol = vec4(c + (uBloom > 0 ? pow(1.0-d, 3.0)*0.4 : 0.0), smoothstep(1.0, 0.94, d));
})";

static const char* VS_PART = R"(#version 300 es
layout(location = 0) in vec4 aData;
uniform vec2 uScreen; uniform vec2 uCam; uniform float uZoom;
void main() {
    vec2 p = (aData.xy - uCam) * uZoom;
    gl_Position = vec4(p / uScreen * 2.0, 0.0, 1.0);
    gl_PointSize = aData.w * uZoom;
})";

static const char* FS_PART = R"(#version 300 es
precision mediump float;
out vec4 fCol;
void main() { if(length(gl_PointCoord - 0.5) > 0.5) discard; fCol = vec4(0.4, 0.9, 0.5, 0.5); })";

RendererGL::RendererGL() {}

GLuint RendererGL::buildProgram(const char* vsS, const char* fsS) {
    auto comp = [](GLenum t, const char* s) { 
        GLuint sh = glCreateShader(t); glShaderSource(sh, 1, &s, 0); glCompileShader(sh); 
        return sh; 
    };
    GLuint v = comp(GL_VERTEX_SHADER, vsS), f = comp(GL_FRAGMENT_SHADER, fsS), p = glCreateProgram();
    glAttachShader(p, v); glAttachShader(p, f); glLinkProgram(p); 
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

void RendererGL::onSurfaceCreated() {
    m_cellProg = buildProgram(VS_CELL, FS_CELL);
    m_partProg = buildProgram(VS_PART, FS_PART);
    std::vector<float> circ = {0,0}; for(int i=0; i<=24; i++){ float t=i*6.28f/24.f; circ.push_back(cos(t)); circ.push_back(sin(t)); }
    glGenVertexArrays(1, &m_cellVao); glBindVertexArray(m_cellVao);
    glGenBuffers(1, &m_circleVbo); glBindBuffer(GL_ARRAY_BUFFER, m_circleVbo);
    glBufferData(GL_ARRAY_BUFFER, circ.size()*4, circ.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, 0);
    glGenBuffers(1, &m_instGeomVbo); glBindBuffer(GL_ARRAY_BUFFER, m_instGeomVbo);
    glBufferData(GL_ARRAY_BUFFER, MAX_CELLS*16, 0, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_FLOAT, 0, 0, 0); glVertexAttribDivisor(1, 1);
    glGenBuffers(1, &m_instColVbo); glBindBuffer(GL_ARRAY_BUFFER, m_instColVbo);
    glBufferData(GL_ARRAY_BUFFER, MAX_CELLS*16, 0, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_FLOAT, 0, 0, 0); glVertexAttribDivisor(2, 1);
    glGenBuffers(1, &m_partVbo);
}

void RendererGL::onSurfaceChanged(int w, int h) { m_width = w; m_height = h; glViewport(0, 0, w, h); }

void RendererGL::render(const SimulationWorld& world, bool vis, float zoom, float cx, float cy, int qP, int qB) {
    glClearColor(0.01f, 0.02f, 0.05f, 1.0f); glClear(GL_COLOR_BUFFER_BIT);
    if(!vis) return;
    if(zoom > 0.7f && qP > 0) {
        m_pBuf.clear(); const auto& g = world.getGrid();
        for(int i=0; i<g.organics.size(); i++) {
            if(g.organics[i] > 0.1f) {
                m_pBuf.push_back((i % g.cols) * g.cellSize); m_pBuf.push_back((i / g.cols) * g.cellSize);
                m_pBuf.push_back(0.0f); m_pBuf.push_back(4.0f);
            }
        }
        glUseProgram(m_partProg);
        glUniform2f(glGetUniformLocation(m_partProg, "uScreen"), m_width, m_height);
        glUniform2f(glGetUniformLocation(m_partProg, "uCam"), cx, cy);
        glUniform1f(glGetUniformLocation(m_partProg, "uZoom"), zoom);
        glBindBuffer(GL_ARRAY_BUFFER, m_partVbo);
        glBufferData(GL_ARRAY_BUFFER, m_pBuf.size()*4, m_pBuf.data(), GL_STREAM_DRAW);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0, 4, GL_FLOAT, 0, 0, 0);
        glDrawArrays(GL_POINTS, 0, m_pBuf.size() / 4);
    }
    std::vector<float> gB, cB; const Cell* c = world.getCells(); int n = 0;
    for(int i=0; i<MAX_CELLS; i++) {
        if(!c[i].active) continue;
        gB.push_back(c[i].posX); gB.push_back(c[i].posY); gB.push_back(c[i].radius); gB.push_back(c[i].hardness);
        cB.push_back(c[i].r); cB.push_back(c[i].g); cB.push_back(c[i].b); cB.push_back(1.0f); n++;
    }
    glUseProgram(m_cellProg);
    glUniform2f(glGetUniformLocation(m_cellProg, "uScreen"), m_width, m_height);
    glUniform2f(glGetUniformLocation(m_cellProg, "uCam"), cx, cy);
    glUniform1f(glGetUniformLocation(m_cellProg, "uZoom"), zoom);
    glUniform1i(glGetUniformLocation(m_cellProg, "uBloom"), qB);
    glBindVertexArray(m_cellVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_instGeomVbo); glBufferSubData(GL_ARRAY_BUFFER, 0, gB.size()*4, gB.data());
    glBindBuffer(GL_ARRAY_BUFFER, m_instColVbo); glBufferSubData(GL_ARRAY_BUFFER, 0, cB.size()*4, cB.data());
    glDrawArraysInstanced(GL_TRIANGLE_FAN, 0, 26, n);
}
