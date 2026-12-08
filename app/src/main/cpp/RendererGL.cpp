#include "RendererGL.hpp"

static const char* V_CELL = R"(#version 300 es
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aGeom;
layout(location = 2) in vec4 aCol;
uniform vec2 uScreen; uniform vec2 uCam; uniform float uZoom;
out vec4 vCol; out vec2 vLP; out float vZ;
void main() {
    vCol = aCol; vLP = aPos; vZ = uZoom;
    vec2 p = (aPos * vec2(aGeom.z, aGeom.z) + aGeom.xy - uCam) * uZoom;
    gl_Position = vec4(p / uScreen * 2.0, 0.0, 1.0);
})";

static const char* F_CELL = R"(#version 300 es
precision mediump float;
in vec4 vCol; in vec2 vLP; in float vZ;
out vec4 fCol;
void main() {
    float d = length(vLP); if(d > 1.0) discard;
    vec3 col = vCol.rgb;
    if(vZ > 0.8) { 
        if(length(vLP - vec2(0.2)) < 0.25) col *= 0.45; // Ядро
        if(vZ > 2.0) col += sin(vLP.x*30.0)*0.03; // LOD 3 детали
    }
    fCol = vec4(col, smoothstep(1.0, 0.95, d));
})";

static const char* V_PART = R"(#version 300 es
layout(location = 0) in vec4 aData;
uniform vec2 uScreen; uniform vec2 uCam; uniform float uZoom;
void main() {
    vec2 p = (aData.xy - uCam) * uZoom;
    gl_Position = vec4(p / uScreen * 2.0, 0.0, 1.0);
    gl_PointSize = aData.w * uZoom;
})";

static const char* F_PART = R"(#version 300 es
precision mediump float;
out vec4 fCol;
void main() { if(length(gl_PointCoord-0.5)>0.5) discard; fCol = vec4(0.4, 0.8, 0.5, 0.45); })";

RendererGL::RendererGL() {}
GLuint RendererGL::build(const char* v, const char* f) {
    auto cp = [](GLenum t, const char* s) { GLuint sh = glCreateShader(t); glShaderSource(sh,1,&s,0); glCompileShader(sh); return sh; };
    GLuint vs = cp(GL_VERTEX_SHADER, v), fs = cp(GL_FRAGMENT_SHADER, f), p = glCreateProgram();
    glAttachShader(p,vs); glAttachShader(p,fs); glLinkProgram(p); return p;
}

void RendererGL::onSurfaceCreated() {
    m_cProg = build(V_CELL, F_CELL); m_pProg = build(V_PART, F_PART);
    std::vector<float> circ = {0,0}; for(int i=0; i<=24; i++){ float t=i*6.28f/24.f; circ.push_back(cos(t)); circ.push_back(sin(t)); }
    glGenVertexArrays(1, &m_cVao); glBindVertexArray(m_cVao);
    glGenBuffers(1, &m_cVbo); glBindBuffer(GL_ARRAY_BUFFER, m_cVbo);
    glBufferData(GL_ARRAY_BUFFER, circ.size()*4, circ.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 2, GL_FLOAT, 0, 0, 0);
    glGenBuffers(1, &m_giVbo); glBindBuffer(GL_ARRAY_BUFFER, m_giVbo);
    glBufferData(GL_ARRAY_BUFFER, MAX_CELLS*16, 0, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 4, GL_FLOAT, 0, 0, 0); glVertexAttribDivisor(1, 1);
    glGenBuffers(1, &m_ciVbo); glBindBuffer(GL_ARRAY_BUFFER, m_ciVbo);
    glBufferData(GL_ARRAY_BUFFER, MAX_CELLS*16, 0, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_FLOAT, 0, 0, 0); glVertexAttribDivisor(2, 1);
    glGenBuffers(1, &m_pVbo);
}

void RendererGL::onSurfaceChanged(int w, int h) { m_w = w; m_h = h; glViewport(0,0,w,h); }

void RendererGL::render(const SimulationWorld& world, bool vis, float zoom, float cx, float cy) {
    glClearColor(0.01f, 0.01f, 0.02f, 1.0f); glClear(GL_COLOR_BUFFER_BIT);
    if(!vis) return;
    if(zoom > 0.6f) {
        m_pBuf.clear(); const auto& g = world.getGrid();
        for(int i=0; i<g.organics.size(); i++) if(g.organics[i]>0.05f) {
            m_pBuf.push_back((i%g.cols)*g.cellSize); m_pBuf.push_back((i/g.cols)*g.cellSize);
            m_pBuf.push_back(0.0f); m_pBuf.push_back(4.0f);
        }
        glUseProgram(m_pProg);
        glUniform2f(glGetUniformLocation(m_pProg, "uScreen"), m_w, m_h);
        glUniform2f(glGetUniformLocation(m_pProg, "uCam"), cx, cy);
        glUniform1f(glGetUniformLocation(m_pProg, "uZoom"), zoom);
        glBindBuffer(GL_ARRAY_BUFFER, m_pVbo); glBufferData(GL_ARRAY_BUFFER, m_pBuf.size()*4, m_pBuf.data(), GL_STREAM_DRAW);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0,4,GL_FLOAT,0,0,0);
        glDrawArrays(GL_POINTS, 0, m_pBuf.size()/4);
    }
    m_gBuf.clear(); m_cBuf.clear();
    const Cell* cells = world.getCells(); int cnt = 0;
    for(int i=0; i<MAX_CELLS; i++) if(cells[i].active) {
        m_gBuf.push_back(cells[i].posX); m_gBuf.push_back(cells[i].posY);
        m_gBuf.push_back(cells[i].radius); m_gBuf.push_back(cells[i].hardness);
        m_cBuf.push_back(cells[i].r); m_cBuf.push_back(cells[i].g); m_cBuf.push_back(cells[i].b); m_cBuf.push_back(1.0f);
        cnt++;
    }
    glUseProgram(m_cProg);
    glUniform2f(glGetUniformLocation(m_cProg, "uScreen"), m_w, m_h);
    glUniform2f(glGetUniformLocation(m_cProg, "uCam"), cx, cy);
    glUniform1f(glGetUniformLocation(m_cProg, "uZoom"), zoom);
    glBindVertexArray(m_cVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_giVbo); glBufferSubData(GL_ARRAY_BUFFER,0,m_gBuf.size()*4,m_gBuf.data());
    glBindBuffer(GL_ARRAY_BUFFER, m_ciVbo); glBufferSubData(GL_ARRAY_BUFFER,0,m_cBuf.size()*4,m_cBuf.data());
    glDrawArraysInstanced(GL_TRIANGLE_FAN, 0, 26, cnt);
}
