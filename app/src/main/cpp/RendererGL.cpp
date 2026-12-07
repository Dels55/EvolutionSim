#include "RendererGL.hpp"

static const char* CELL_VS = R"(#version 300 es
layout(location = 0) in vec2 aPos; layout(location = 1) in vec4 aGeom; layout(location = 2) in vec4 aCol;
uniform vec2 uScreen; uniform vec2 uCam; uniform float uZoom;
out vec4 vCol; out vec2 vLP; out float uZ;
void main() {
    vCol = aCol; vLP = aPos; uZ = uZoom;
    vec2 p = (aPos * vec2(aGeom.z, aGeom.z) + aGeom.xy - uCam) * uZoom;
    gl_Position = vec4(p/uScreen * 2.0, 0.0, 1.0);
})";

static const char* CELL_FS = R"(#version 300 es
precision mediump float;
in vec4 vCol; in vec2 vLP; in float uZ;
uniform int uBloom; out vec4 fCol;
void main() {
    float d = length(vLP); if(d > 1.0) discard;
    vec3 c = vCol.rgb;
    if(uZ > 1.0) { // LOD 2: Органеллы
        if(length(vLP - vec2(0.2, 0.2)) < 0.25) c *= 0.4;
        if(uZ > 2.5) c += sin(vLP.x*30.0)*0.03; // LOD 3
    }
    float alpha = smoothstep(1.0, 0.95, d);
    float g = (uBloom > 0) ? pow(1.0-d, 3.0)*0.5 : 0.0;
    fCol = vec4(c + g, alpha);
})";

static const char* PART_VS = R"(#version 300 es
layout(location = 0) in vec4 aData;
uniform vec2 uScreen; uniform vec2 uCam; uniform float uZoom;
out vec3 vC;
void main() {
    vC = (aData.z > 0.5) ? vec3(0.9) : vec3(0.3, 0.8, 0.4);
    vec2 p = (aData.xy - uCam) * uZoom;
    gl_Position = vec4(p/uScreen * 2.0, 0.0, 1.0);
    gl_PointSize = aData.w * uZoom;
})";

static const char* PART_FS = R"(#version 300 es
precision mediump float;
in vec3 vC; out vec4 fCol;
void main() { if(length(gl_PointCoord-0.5)>0.5) discard; fCol = vec4(vC, 0.4); })";

RendererGL::RendererGL() {}
GLuint RendererGL::buildProgram(const char* vsS, const char* fsS) {
    auto c = [](GLenum t, const char* s) { 
        GLuint sh = glCreateShader(t); glShaderSource(sh,1,&s,0); glCompileShader(sh); 
        return sh; 
    };
    GLuint v = c(GL_VERTEX_SHADER, vsS), f = c(GL_FRAGMENT_SHADER, fsS), p = glCreateProgram();
    glAttachShader(p,v); glAttachShader(p,f); glLinkProgram(p); 
    glDeleteShader(v); glDeleteShader(f);
    return p;
}

void RendererGL::onSurfaceCreated() {
    m_cellProg = buildProgram(CELL_VS, CELL_FS);
    m_partProg = buildProgram(PART_VS, PART_FS);
    std::vector<float> circ = {0,0}; for(int i=0; i<=24; i++) { float t=i*6.28f/24.0f; circ.push_back(cos(t)); circ.push_back(sin(t)); }
    glGenVertexArrays(1, &m_cellVao); glBindVertexArray(m_cellVao);
    glGenBuffers(1, &m_circleVbo); glBindBuffer(GL_ARRAY_BUFFER, m_circleVbo);
    glBufferData(GL_ARRAY_BUFFER, circ.size()*4, circ.data(), GL_STATIC_DRAW);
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
    if(zoom > 0.7f && qP > 0) {
        m_partBuf.clear();
        const auto& g = world.getGrid();
        for(int i=0; i<g.organics.size(); i++) {
            if(g.organics[i] > 0.05f) {
                m_partBuf.push_back((i%g.cols)*g.cellSize); m_partBuf.push_back((i/g.cols)*g.cellSize);
                m_partBuf.push_back(0.0f); m_partBuf.push_back(4.0f);
            }
        }
        glUseProgram(m_partProg);
        glUniform2f(glGetUniformLocation(m_partProg, "uScreen"), m_w, m_h);
        glUniform2f(glGetUniformLocation(m_partProg, "uCam"), cx, cy);
        glUniform1f(glGetUniformLocation(m_partProg, "uZoom"), zoom);
        glBindBuffer(GL_ARRAY_BUFFER, m_partVbo);
        glBufferData(GL_ARRAY_BUFFER, m_partBuf.size()*4, m_partBuf.data(), GL_STREAM_DRAW);
        glEnableVertexAttribArray(0); glVertexAttribPointer(0,4,GL_FLOAT,0,0,0);
        glDrawArrays(GL_POINTS, 0, m_partBuf.size()/4);
    }
    m_geomBuf.clear(); m_colBuf.clear();
    const Cell* cells = world.getCells();
    int count = 0;
    for(int i=0; i<MAX_CELLS; i++) {
        if(!cells[i].active) continue;
        m_geomBuf.push_back(cells[i].posX); m_geomBuf.push_back(cells[i].posY);
        m_geomBuf.push_back(cells[i].radius); m_geomBuf.push_back(cells[i].hardness);
        m_colBuf.push_back(cells[i].r); m_colBuf.push_back(cells[i].g); m_colBuf.push_back(cells[i].b); m_colBuf.push_back(1.0f);
        count++;
    }
    glUseProgram(m_cellProg);
    glUniform2f(glGetUniformLocation(m_cellProg, "uScreen"), m_w, m_h);
    glUniform2f(glGetUniformLocation(m_cellProg, "uCam"), cx, cy);
    glUniform1f(glGetUniformLocation(m_cellProg, "uZoom"), zoom);
    glUniform1i(glGetUniformLocation(m_cellProg, "uBloom"), qB);
    glBindVertexArray(m_cellVao);
    glBindBuffer(GL_ARRAY_BUFFER, m_instGeomVbo); glBufferSubData(GL_ARRAY_BUFFER,0,m_geomBuf.size()*4,m_geomBuf.data());
    glBindBuffer(GL_ARRAY_BUFFER, m_instColVbo); glBufferSubData(GL_ARRAY_BUFFER,0,m_colBuf.size()*4,m_colBuf.data());
    glDrawArraysInstanced(GL_TRIANGLE_FAN, 0, 26, count);
}
