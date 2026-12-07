#include "RendererGL.hpp"

static const char* CVS = R"(#version 300 es
layout(location = 0) in vec2 aPos; layout(location = 1) in vec4 aGeom; layout(location = 2) in vec4 aCol;
uniform vec2 uS; uniform vec2 uC; uniform float uZ;
out vec4 vC; out vec2 vL; out float vZ;
void main() {
    vC = aCol; vL = aPos; vZ = uZ;
    vec2 p = (aPos * vec2(aGeom.z, aGeom.z) + aGeom.xy - uC) * uZ;
    gl_Position = vec4(p/uS * 2.0, 0.0, 1.0);
})";

static const char* CFS = R"(#version 300 es
precision mediump float;
in vec4 vC; in vec2 vL; in float vZ;
uniform int uB; out vec4 f;
void main() {
    float d = length(vL); if(d > 1.0) discard;
    vec3 col = vC.rgb;
    if(vZ > 1.0) { if(length(vL - vec2(0.2)) < 0.25) col *= 0.5; }
    f = vec4(col + (uB > 0 ? pow(1.0-d, 3.0)*0.5 : 0.0), smoothstep(1.0, 0.95, d));
})";

static const char* PVS = R"(#version 300 es
layout(location = 0) in vec4 aD;
uniform vec2 uS; uniform vec2 uC; uniform float uZ;
void main() {
    vec2 p = (aD.xy - uC) * uZ;
    gl_Position = vec4(p/uS * 2.0, 0.0, 1.0);
    gl_PointSize = aD.w * uZ;
})";

static const char* PFS = R"(#version 300 es
precision mediump float;
out vec4 f;
void main() { if(length(gl_PointCoord-0.5)>0.5) discard; f = vec4(0.4, 0.8, 0.4, 0.5); })";

RendererGL::RendererGL() {}
GLuint RendererGL::buildProgram(const char* vs, const char* fs) {
    auto comp = [](GLenum t, const char* s) { GLuint sh = glCreateShader(t); glShaderSource(sh,1,&s,0); glCompileShader(sh); return sh; };
    GLuint v = comp(GL_VERTEX_SHADER, vs), f = comp(GL_FRAGMENT_SHADER, fs), p = glCreateProgram();
    glAttachShader(p,v); glAttachShader(p,f); glLinkProgram(p); return p;
}

void RendererGL::onSurfaceCreated() {
    m_cellProg = buildProgram(CVS, CFS); m_partProg = buildProgram(PVS, PFS);
    std::vector<float> c = {0,0}; for(int i=0; i<=24; i++) { float t=i*6.28f/24.f; c.push_back(std::cos(t)); c.push_back(std::sin(t)); }
    glGenVertexArrays(1, &m_cellVao); glBindVertexArray(m_cellVao);
    glGenBuffers(1, &m_circleVbo); glBindBuffer(GL_ARRAY_BUFFER, m_circleVbo);
    glBufferData(GL_ARRAY_BUFFER, c.size()*4, c.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0,2,GL_FLOAT,0,0,0);
    glGenBuffers(1, &m_instGeomVbo); glBindBuffer(GL_ARRAY_BUFFER, m_instGeomVbo);
    glBufferData(GL_ARRAY_BUFFER, MAX_CELLS*16, 0, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1,4,GL_FLOAT,0,0,0); glVertexAttribDivisor(1,1);
    glGenBuffers(1, &m_instColVbo); glBindBuffer(GL_ARRAY_BUFFER, m_instColVbo);
    glBufferData(GL_ARRAY_BUFFER, MAX_CELLS*16, 0, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(2); glVertexAttribPointer(2,4,GL_FLOAT,0,0,0); glVertexAttribDivisor(2,1);
    glGenBuffers(1, &m_partVbo);
}

void RendererGL::onSurfaceChanged(int w, int h) { m_w=w; m_h=h; glViewport(0,0,w,h); }

void RendererGL::render(const SimulationWorld& world, bool vis, float zoom, float cx, float cy, int qP, int qB) {
    glClearColor(0.01f, 0.02f, 0.04f, 1.0f); glClear(GL_COLOR_BUFFER_BIT);
    if(!vis) return;
    std::vector<float> gBuf, cBuf; const Cell* cells = world.getCells(); int cnt = 0;
    for(int i=0; i<MAX_CELLS; i++) {
        if(!cells[i].active) continue;
        gBuf.push_back(cells[i].posX); gBuf.push_back(cells[i].posY);
        gBuf.push_back(cells[i].radius); gBuf.push_back(cells[i].hardness);
        cBuf.push_back(cells[i].r); cBuf.push_back(cells[i].g); cBuf.push_back(cells[i].b); cBuf.push_back(1.0f);
        cnt++;
    }
    glUseProgram(m_cellProg);
    glUniform2f(glGetUniformLocation(m_cellProg, "uS"), m_w, m_h);
    glUniform2f(glGetUniformLocation(m_cellProg, "uC"), cx, cy);
    glUniform1f(glGetUniformLocation(m_cellProg, "uZ"), zoom);
    glUniform1i(glGetUniformLocation(m_cellProg, "uB"), qB);
    glBindVertexArray(m_cellVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_instGeomVbo); glBufferSubData(GL_ARRAY_BUFFER,0,gBuf.size()*4,gBuf.data());
    glBindBuffer(GL_ARRAY_BUFFER, m_instColVbo); glBufferSubData(GL_ARRAY_BUFFER,0,cBuf.size()*4,cBuf.data());
    glDrawArraysInstanced(GL_TRIANGLE_FAN, 0, 26, cnt);
}
