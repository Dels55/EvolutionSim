#include "RendererGL.hpp"

static const char* V_CELL = R"(#version 300 es
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aGeom;
layout(location = 2) in vec4 aCol;
uniform vec2 uScreen; uniform vec2 uCam; uniform float uZoom;
out vec4 vCol; out vec2 vLP; out float vZoom;
void main() {
    vCol = aCol; vLP = aPos; vZoom = uZoom;
    vec2 p = (aPos * vec2(aGeom.z, aGeom.z) + aGeom.xy - uCam) * uZoom;
    gl_Position = vec4(p / uScreen * 2.0, 0.0, 1.0);
})";

static const char* F_CELL = R"(#version 300 es
precision mediump float;
in vec4 vCol; in vec2 vLP; in float vZoom;
uniform int uBloom; out vec4 fCol;
void main() {
    float d = length(vLP); if(d > 1.0) discard;
    vec3 c = vCol.rgb;
    if(vZoom > 1.2) { 
        if(length(vLP - vec2(0.2)) < 0.25) c *= 0.5; // Ядро
    }
    float a = smoothstep(1.0, 0.96, d);
    fCol = vec4(c + (uBloom > 0 ? pow(1.0-d, 3.0)*0.4 : 0.0), a);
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
void main() { if(length(gl_PointCoord-0.5)>0.5) discard; fCol = vec4(0.4, 0.8, 0.5, 0.5); })";

RendererGL::RendererGL() {}
GLuint RendererGL::build(const char* v, const char* f) {
    auto compile = [](GLenum t, const char* s) {
        GLuint sh = glCreateShader(t); glShaderSource(sh, 1, &s, 0); glCompileShader(sh); return sh;
    };
    GLuint vs = compile(GL_VERTEX_SHADER, v), fs = compile(GL_FRAGMENT_SHADER, f), p = glCreateProgram();
    glAttachShader(p, vs); glAttachShader(p, fs); glLinkProgram(p); return p;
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

void RendererGL::render(const SimulationWorld& world, bool vis, float zoom, float cx, float cy, int qP, int qB) {
    glClearColor(0,0,0,1); glClear(GL_COLOR_BUFFER_BIT);
    if(!vis) return;
    m_gB.clear(); m_cB.clear();
    const Cell* cells = world.getCells(); int cnt = 0;
    for(int i=0; i<MAX_CELLS; i++) {
        if(!cells[i].active) continue;
        m_gB.push_back(cells[i].posX); m_gB.push_back(cells[i].posY);
        m_gB.push_back(cells[i].radius); m_gB.push_back(cells[i].hardness);
        m_cB.push_back(cells[i].r); m_cB.push_back(cells[i].g); m_cB.push_back(cells[i].b); m_cB.push_back(1.0f);
        cnt++;
    }
    glUseProgram(m_cProg);
    glUniform2f(glGetUniformLocation(m_cProg, "uScreen"), m_w, m_h);
    glUniform2f(glGetUniformLocation(m_cProg, "uCam"), cx, cy);
    glUniform1f(glGetUniformLocation(m_cProg, "uZoom"), zoom);
    glUniform1i(glGetUniformLocation(m_cProg, "uBloom"), qB);
    glBindVertexArray(m_cVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_giVbo); glBufferSubData(GL_ARRAY_BUFFER,0,m_gB.size()*4,m_gB.data());
    glBindBuffer(GL_ARRAY_BUFFER, m_ciVbo); glBufferSubData(GL_ARRAY_BUFFER,0,m_cB.size()*4,m_cB.data());
    glDrawArraysInstanced(GL_TRIANGLE_FAN, 0, 26, cnt);
}
