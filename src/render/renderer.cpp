#include "render/renderer.hpp"
#include "stb_image_write.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace pd {

namespace {

struct TrackVertex {
    float px, py, pz;
    float nx, ny, nz;
    float r, g, b;
    float u, v;
    float faceType;
};

struct ShipVertex {
    float px, py, pz;
    float nx, ny, nz;
    float matId;
};

Mat4 invertMat4(const Mat4& mat) {
    const float* m = mat.m;
    float inv[16];
    inv[0]  =  m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
    inv[4]  = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
    inv[8]  =  m[4]*m[9]*m[15]  - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
    inv[12] = -m[4]*m[9]*m[14]  + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
    inv[1]  = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
    inv[5]  =  m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
    inv[9]  = -m[0]*m[9]*m[15]  + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
    inv[13] =  m[0]*m[9]*m[14]  - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
    inv[2]  =  m[1]*m[6]*m[15]  - m[1]*m[7]*m[14]  - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7]  - m[13]*m[3]*m[6];
    inv[6]  = -m[0]*m[6]*m[15]  + m[0]*m[7]*m[14]  + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7]  + m[12]*m[3]*m[6];
    inv[10] =  m[0]*m[5]*m[15]  - m[0]*m[7]*m[13]  - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7]  - m[12]*m[3]*m[5];
    inv[14] = -m[0]*m[5]*m[14]  + m[0]*m[6]*m[13]  + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6]  + m[12]*m[2]*m[5];
    inv[3]  = -m[1]*m[6]*m[11]  + m[1]*m[7]*m[10]  + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7]   + m[9]*m[3]*m[6];
    inv[7]  =  m[0]*m[6]*m[11]  - m[0]*m[7]*m[10]  - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7]   - m[8]*m[3]*m[6];
    inv[11] = -m[0]*m[5]*m[11]  + m[0]*m[7]*m[9]   + m[4]*m[1]*m[11] - m[4]*m[3]*m[9]  - m[8]*m[1]*m[7]   + m[8]*m[3]*m[5];
    inv[15] =  m[0]*m[5]*m[10]  - m[0]*m[6]*m[9]   - m[4]*m[1]*m[10] + m[4]*m[2]*m[9]  + m[8]*m[1]*m[6]   - m[8]*m[2]*m[5];

    float det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
    Mat4 out = Mat4::identity();
    if (std::fabs(det) > 1e-8f) {
        float invDet = 1.0f / det;
        for (int i = 0; i < 16; ++i) out.m[i] = inv[i] * invDet;
    }
    return out;
}

void pushQuad(std::vector<TrackVertex>& verts,
              const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d,
              const Vec3& col, float faceType, float v0, float v1) {
    Vec3 n = normalize(cross(b - a, c - a));
    TrackVertex va{a.x, a.y, a.z, n.x, n.y, n.z, col.x, col.y, col.z, 0.0f, v0, faceType};
    TrackVertex vb{b.x, b.y, b.z, n.x, n.y, n.z, col.x, col.y, col.z, 1.0f, v0, faceType};
    TrackVertex vc{c.x, c.y, c.z, n.x, n.y, n.z, col.x, col.y, col.z, 1.0f, v1, faceType};
    TrackVertex vd{d.x, d.y, d.z, n.x, n.y, n.z, col.x, col.y, col.z, 0.0f, v1, faceType};
    verts.push_back(va); verts.push_back(vb); verts.push_back(vc);
    verts.push_back(va); verts.push_back(vc); verts.push_back(vd);
}

void pushShipTri(std::vector<ShipVertex>& v, const Vec3& a, const Vec3& b, const Vec3& c, float matId) {
    Vec3 n = normalize(cross(b - a, c - a));
    v.push_back({a.x, a.y, a.z, n.x, n.y, n.z, matId});
    v.push_back({b.x, b.y, b.z, n.x, n.y, n.z, matId});
    v.push_back({c.x, c.y, c.z, n.x, n.y, n.z, matId});
}

void pushShipQuad(std::vector<ShipVertex>& v, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, float matId) {
    pushShipTri(v, a, b, c, matId);
    pushShipTri(v, a, c, d, matId);
}

Mat4 makeShipModelMatrix(const Vec3& pos, const Vec3& fwd, const Vec3& up) {
    Vec3 f = normalize(fwd);
    Vec3 r = normalize(cross(f, up));
    Vec3 u = normalize(cross(r, f));
    Mat4 m = Mat4::identity();
    // Local +Z = forward, +X = right, +Y = up
    m.m[0] = r.x; m.m[1] = r.y; m.m[2]  = r.z; m.m[3]  = 0.0f;
    m.m[4] = u.x; m.m[5] = u.y; m.m[6]  = u.z; m.m[7]  = 0.0f;
    m.m[8] = f.x; m.m[9] = f.y; m.m[10] = f.z; m.m[11] = 0.0f;
    m.m[12] = pos.x; m.m[13] = pos.y; m.m[14] = pos.z; m.m[15] = 1.0f;
    return m;
}

} // namespace

const char* postShaderName(PostShaderPreset p) {
    switch (p) {
        case PostShaderPreset::BloomAcesFxaa:  return "Modern HDR Bloom + ACES + FXAA";
        case PostShaderPreset::SciFiOverdrive: return "Sci-Fi Overdrive (HD)";
        case PostShaderPreset::CrtLottes:      return "CRT-Lottes (Amiga 1084S)";
        case PostShaderPreset::AmigaDither:    return "Amiga 12-bit Bayer Dither (HD-2D)";
        case PostShaderPreset::Passthrough:    return "Clean ACES Passthrough";
        default: return "Unknown";
    }
}

bool Renderer::init(const std::string& shaderDir, int width, int height) {
    shaderDir_ = shaderDir;
    winW_ = std::max(width, 1);
    winH_ = std::max(height, 1);

    glGenVertexArrays(1, &emptyVao_);
    glGenVertexArrays(1, &trackVao_);
    glGenBuffers(1, &trackVbo_);
    glGenVertexArrays(1, &shipVao_);
    glGenBuffers(1, &shipVbo_);
    glGenVertexArrays(1, &shadowVao_);
    glGenBuffers(1, &shadowVbo_);

    buildShipMesh();
    if (!hudRenderer_.init(shaderDir_)) return false;
    if (!reloadShaders()) return false;
    return createFBO(winW_, winH_) && createMirrorFBO(174, 99);
}

void Renderer::shutdown() {
    destroyFBO();
    destroyMirrorFBO();
    hudRenderer_.shutdown();
    if (cockpitTex_) { glDeleteTextures(1, &cockpitTex_); cockpitTex_ = 0; }
    for (GLuint& t : joyTex_)     { if (t) { glDeleteTextures(1, &t); t = 0; } }
    for (GLuint& t : startLtTex_) { if (t) { glDeleteTextures(1, &t); t = 0; } }
    for (GLuint& t : damgTex_)    { if (t) { glDeleteTextures(1, &t); t = 0; } }
    for (GLuint& t : flagTex_)    { if (t) { glDeleteTextures(1, &t); t = 0; } }
    for (GLuint& t : ltngTex_)    { if (t) { glDeleteTextures(1, &t); t = 0; } }
    if (pitShipTex_)  { glDeleteTextures(1, &pitShipTex_); pitShipTex_ = 0; }
    if (pitInsetTex_) { glDeleteTextures(1, &pitInsetTex_); pitInsetTex_ = 0; }
    if (shadowVbo_)  { glDeleteBuffers(1, &shadowVbo_); shadowVbo_ = 0; }
    if (shadowVao_)  { glDeleteVertexArrays(1, &shadowVao_); shadowVao_ = 0; }
    if (shipVbo_)    { glDeleteBuffers(1, &shipVbo_); shipVbo_ = 0; }
    if (shipVao_)    { glDeleteVertexArrays(1, &shipVao_); shipVao_ = 0; }
    if (trackVbo_)   { glDeleteBuffers(1, &trackVbo_); trackVbo_ = 0; }
    if (trackVao_)   { glDeleteVertexArrays(1, &trackVao_); trackVao_ = 0; }
    if (emptyVao_)   { glDeleteVertexArrays(1, &emptyVao_); emptyVao_ = 0; }
    trackShader_.destroy();
    shipShader_.destroy();
    skyShader_.destroy();
    overlayShader_.destroy();
    rectTexShader_.destroy();
    for (auto& p : postShaders_) p.destroy();
}

void Renderer::resize(int width, int height) {
    winW_ = std::max(width, 1);
    winH_ = std::max(height, 1);
}

void Renderer::computePresentViewport(bool modernMode, int winW, int winH, int& outX, int& outY, int& outW, int& outH) {
    winW = std::max(winW, 1);
    winH = std::max(winH, 1);
    if (modernMode) {
        outX = 0; outY = 0; outW = winW; outH = winH;
        return;
    }
    // Authentic Amiga 320x200 displayed at classic 4:3 CRT aspect ratio (pillarboxed/letterboxed cleanly!)
    constexpr float kAmigaAspect = 4.0f / 3.0f;
    float winAspect = float(winW) / float(winH);
    if (winAspect > kAmigaAspect) {
        outH = winH;
        outW = std::max(1, int(std::round(float(winH) * kAmigaAspect)));
        outX = (winW - outW) / 2;
        outY = 0;
    } else {
        outW = winW;
        outH = std::max(1, int(std::round(float(winW) / kAmigaAspect)));
        outX = 0;
        outY = (winH - outH) / 2;
    }
}

bool Renderer::reloadShaders() {
    const std::string d = shaderDir_ + "/";
    bool ok = true;
    ok &= trackShader_.loadFromFiles(d + "track_3d.vert", d + "track_3d.frag");
    ok &= shipShader_.loadFromFiles(d + "ship_3d.vert", d + "ship_3d.frag");
    ok &= skyShader_.loadFromFiles(d + "sky_dome.vert", d + "sky_dome.frag");
    ok &= overlayShader_.loadFromFiles(d + "fullscreen.vert", d + "overlay_2d.frag");
    ok &= rectTexShader_.loadFromFiles(d + "rect_2d.vert", d + "overlay_2d.frag");
    ok &= postShaders_[int(PostShaderPreset::BloomAcesFxaa)].loadFromFiles(d + "fullscreen.vert", d + "post_bloom_aces.frag");
    ok &= postShaders_[int(PostShaderPreset::SciFiOverdrive)].loadFromFiles(d + "fullscreen.vert", d + "post_scifi_overdrive.frag");
    ok &= postShaders_[int(PostShaderPreset::CrtLottes)].loadFromFiles(d + "fullscreen.vert", d + "post_crt_lottes.frag");
    ok &= postShaders_[int(PostShaderPreset::AmigaDither)].loadFromFiles(d + "fullscreen.vert", d + "post_amiga_dither.frag");
    ok &= postShaders_[int(PostShaderPreset::Passthrough)].loadFromFiles(d + "fullscreen.vert", d + "post_passthrough.frag");
    ok &= hudRenderer_.reloadShaders();
    if (ok) std::printf("[Renderer] Loaded/reloaded all GLSL shaders from %s\n", shaderDir_.c_str());
    return ok;
}

void Renderer::buildShipMesh() {
    // Sleek iconic Powerdrome wedge hover-racer (scaled to ~170 wide x 55 tall x 230 long in track world units)
    std::vector<ShipVertex> v;
    const Vec3 nose   = {  0.0f,  -4.0f,  120.0f};
    const Vec3 midTop = {  0.0f,  34.0f,   10.0f};
    const Vec3 midBot = {  0.0f, -18.0f,   10.0f};
    const Vec3 rearTopL = {-42.0f,  26.0f, -100.0f};
    const Vec3 rearTopR = { 42.0f,  26.0f, -100.0f};
    const Vec3 rearBotL = {-48.0f, -16.0f, -100.0f};
    const Vec3 rearBotR = { 48.0f, -16.0f, -100.0f};
    const Vec3 wingL    = {-105.0f, -6.0f,  -85.0f};
    const Vec3 wingR    = { 105.0f, -6.0f,  -85.0f};
    const Vec3 wingFwdL = { -36.0f,  2.0f,   45.0f};
    const Vec3 wingFwdR = {  36.0f,  2.0f,   45.0f};

    // Main fuselage nose & dorsal spine (primary color = mat 0)
    pushShipTri(v, nose, wingFwdL, midTop, 0.0f);
    pushShipTri(v, nose, midTop, wingFwdR, 0.0f);
    pushShipTri(v, nose, midBot, wingFwdL, 1.0f);
    pushShipTri(v, nose, wingFwdR, midBot, 1.0f);

    // Rear fuselage deck & sides
    pushShipQuad(v, midTop, rearTopL, rearTopR, midTop, 0.0f);
    pushShipTri(v, midTop, wingFwdL, rearTopL, 0.0f);
    pushShipTri(v, midTop, rearTopR, wingFwdR, 0.0f);
    pushShipQuad(v, rearTopL, rearBotL, rearBotR, rearTopR, 1.0f);
    pushShipQuad(v, midBot, rearBotR, rearBotL, midBot, 1.0f);

    // Swept delta wings (accent stripe = mat 1 on outer wing, primary on inner)
    pushShipTri(v, wingFwdL, wingL, rearTopL, 1.0f);
    pushShipTri(v, wingFwdL, rearBotL, wingL, 1.0f);
    pushShipTri(v, wingL, rearBotL, rearTopL, 0.0f);

    pushShipTri(v, wingFwdR, rearTopR, wingR, 1.0f);
    pushShipTri(v, wingFwdR, wingR, rearBotR, 1.0f);
    pushShipTri(v, wingR, rearTopR, rearBotR, 0.0f);

    // Cockpit canopy dome (dark glass = mat 2)
    const Vec3 canFwd = {  0.0f, 20.0f,  58.0f};
    const Vec3 canTop = {  0.0f, 44.0f,   0.0f};
    const Vec3 canL   = {-20.0f, 24.0f, -15.0f};
    const Vec3 canR   = { 20.0f, 24.0f, -15.0f};
    const Vec3 canRear= {  0.0f, 28.0f, -52.0f};
    pushShipTri(v, canFwd, canL, canTop, 2.0f);
    pushShipTri(v, canFwd, canTop, canR, 2.0f);
    pushShipTri(v, canTop, canL, canRear, 2.0f);
    pushShipTri(v, canTop, canRear, canR, 2.0f);

    // Twin glowing blue/cyan plasma thruster cones (mat 3 -> triggers HDR Bloom!)
    for (float sx : {-24.0f, 24.0f}) {
        Vec3 tip = {sx, 4.0f, -142.0f};
        Vec3 t0  = {sx - 12.0f,  15.0f, -101.0f};
        Vec3 t1  = {sx + 12.0f,  15.0f, -101.0f};
        Vec3 t2  = {sx + 12.0f,  -7.0f, -101.0f};
        Vec3 t3  = {sx - 12.0f,  -7.0f, -101.0f};
        pushShipQuad(v, t0, t1, t2, t3, 3.0f);
        pushShipTri(v, t0, tip, t1, 3.0f);
        pushShipTri(v, t1, tip, t2, 3.0f);
        pushShipTri(v, t2, tip, t3, 3.0f);
        pushShipTri(v, t3, tip, t0, 3.0f);
    }

    shipVertCount_ = GLsizei(v.size());
    glBindVertexArray(shipVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shipVbo_);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(v.size() * sizeof(ShipVertex)), v.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ShipVertex), reinterpret_cast<void*>(offsetof(ShipVertex, px)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ShipVertex), reinterpret_cast<void*>(offsetof(ShipVertex, nx)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(ShipVertex), reinterpret_cast<void*>(offsetof(ShipVertex, matId)));
    glBindVertexArray(0);

    // Build grounded delta-wing floor drop-shadow polygon (matId = 4.0)
    std::vector<ShipVertex> sv;
    const Vec3 sn = {   0.0f, 0.0f,  130.0f};
    const Vec3 swL= {-118.0f, 0.0f,  -95.0f};
    const Vec3 swR= { 118.0f, 0.0f,  -95.0f};
    const Vec3 srL= { -52.0f, 0.0f, -115.0f};
    const Vec3 srR= {  52.0f, 0.0f, -115.0f};
    pushShipTri(sv, sn, swL, srL, 4.0f);
    pushShipTri(sv, sn, srL, srR, 4.0f);
    pushShipTri(sv, sn, srR, swR, 4.0f);
    shadowVertCount_ = GLsizei(sv.size());
    glBindVertexArray(shadowVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shadowVbo_);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(sv.size() * sizeof(ShipVertex)), sv.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ShipVertex), reinterpret_cast<void*>(offsetof(ShipVertex, px)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ShipVertex), reinterpret_cast<void*>(offsetof(ShipVertex, nx)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(ShipVertex), reinterpret_cast<void*>(offsetof(ShipVertex, matId)));
    glBindVertexArray(0);
}

bool Renderer::createFBO(int w, int h) {
    if (fbo_ && fboW_ == w && fboH_ == h) return true;
    destroyFBO();
    fboW_ = std::max(w, 1);
    fboH_ = std::max(h, 1);

    glGenFramebuffers(1, &fbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);

    glGenTextures(1, &fboColorTex_);
    glBindTexture(GL_TEXTURE_2D, fboColorTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, fboW_, fboH_, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fboColorTex_, 0);

    glGenRenderbuffers(1, &fboDepthRb_);
    glBindRenderbuffer(GL_RENDERBUFFER, fboDepthRb_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, fboW_, fboH_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, fboDepthRb_);

    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return status == GL_FRAMEBUFFER_COMPLETE;
}

void Renderer::destroyFBO() {
    if (fboDepthRb_)  { glDeleteRenderbuffers(1, &fboDepthRb_); fboDepthRb_ = 0; }
    if (fboColorTex_) { glDeleteTextures(1, &fboColorTex_); fboColorTex_ = 0; }
    if (fbo_)         { glDeleteFramebuffers(1, &fbo_); fbo_ = 0; }
    fboW_ = fboH_ = 0;
}

bool Renderer::createMirrorFBO(int w, int h) {
    if (mirrorFbo_ && mirrorW_ == w && mirrorH_ == h) return true;
    destroyMirrorFBO();
    mirrorW_ = std::max(w, 1);
    mirrorH_ = std::max(h, 1);

    glGenFramebuffers(1, &mirrorFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, mirrorFbo_);

    glGenTextures(1, &mirrorColorTex_);
    glBindTexture(GL_TEXTURE_2D, mirrorColorTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, mirrorW_, mirrorH_, 0, GL_RGBA, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, mirrorColorTex_, 0);

    glGenRenderbuffers(1, &mirrorDepthRb_);
    glBindRenderbuffer(GL_RENDERBUFFER, mirrorDepthRb_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, mirrorW_, mirrorH_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, mirrorDepthRb_);

    GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return status == GL_FRAMEBUFFER_COMPLETE;
}

void Renderer::destroyMirrorFBO() {
    if (mirrorDepthRb_)  { glDeleteRenderbuffers(1, &mirrorDepthRb_); mirrorDepthRb_ = 0; }
    if (mirrorColorTex_) { glDeleteTextures(1, &mirrorColorTex_); mirrorColorTex_ = 0; }
    if (mirrorFbo_)      { glDeleteFramebuffers(1, &mirrorFbo_); mirrorFbo_ = 0; }
    mirrorW_ = mirrorH_ = 0;
}

GLuint Renderer::uploadTextureRGBA(const ImageRGBA& img, bool linearFilter) {
    if (img.width <= 0 || img.height <= 0 || img.rgba.empty()) return 0;
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, img.width, img.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, img.rgba.data());
    GLint filt = linearFilter ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filt);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filt);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return tex;
}

void Renderer::setCockpitTexture(const ImageRGBA& img, bool isCustomOverride) {
    if (cockpitTex_) { glDeleteTextures(1, &cockpitTex_); cockpitTex_ = 0; }
    ImageRGBA copy = img;
    if (!isCustomOverride && !copy.indexed.empty()) {
        if (copy.width == 320 && copy.height == 256) {
            copy.height = 200;
            copy.indexed.resize(size_t(copy.width) * 200);
            copy.rgba.resize(size_t(copy.width) * 200 * 4);
        }
        const int topBarEnd = 18;
        const int dashStart = 152;
        for (int y = topBarEnd; y < std::min(dashStart, copy.height); ++y) {
            for (int x = 0; x < copy.width; ++x) {
                size_t idx = size_t(y) * size_t(copy.width) + size_t(x);
                if (copy.indexed[idx] == 0) {
                    copy.rgba[idx * 4 + 3] = 0;
                }
            }
        }
    }
    cockpitTex_ = uploadTextureRGBA(copy, isCustomOverride);
}

void Renderer::setCockpitBobSprites(const std::vector<ImageRGBA>& bobs,
                                     const std::vector<ColorRGB>& cockpitPalette) {
    auto uploadSlot = [&](size_t idx, GLuint& dst, bool remapPalette) {
        if (dst) { glDeleteTextures(1, &dst); dst = 0; }
        if (idx >= bobs.size()) return;
        ImageRGBA copy = bobs[idx];
        // Amiga Blitter draws boblib bitplanes onto the 16-color COCKPIT playfield,
        // so cockpit BOBs (JOY, STARTLT, DAMG, FLAG, LTNG) display using COCKPIT's CMAP!
        if (remapPalette && !cockpitPalette.empty() && !copy.indexed.empty()) {
            const size_t nPix = copy.indexed.size();
            copy.rgba.resize(nPix * 4);
            for (size_t i = 0; i < nPix; ++i) {
                uint8_t ci = copy.indexed[i];
                ColorRGB c = (ci < cockpitPalette.size()) ? cockpitPalette[ci] : ColorRGB{0, 0, 0};
                copy.rgba[i * 4 + 0] = c.r;
                copy.rgba[i * 4 + 1] = c.g;
                copy.rgba[i * 4 + 2] = c.b;
                copy.rgba[i * 4 + 3] = (ci == 0) ? 0 : 255;
            }
        }
        dst = uploadTextureRGBA(copy, false);
    };
    for (size_t i = 0; i < 5; ++i) uploadSlot(12 + i, joyTex_[i],     true); // JOY0..JOY4
    for (size_t i = 0; i < 8; ++i) uploadSlot(26 + i, startLtTex_[i], true); // STARTLT0..STARTLT7
    for (size_t i = 0; i < 8; ++i) uploadSlot(3  + i, damgTex_[i],    true); // DAMG0..DAMG56
    for (size_t i = 0; i < 3; ++i) uploadSlot(41 + i, flagTex_[i],    true); // FLAG1..FLAG3
    for (size_t i = 0; i < 2; ++i) uploadSlot(54 + i, ltngTex_[i],    true); // LTNGLT, LTNGRT
}

void Renderer::setPitBobSprites(const ImageRGBA& topRacer, const ImageRGBA& inset) {
    if (pitShipTex_)  { glDeleteTextures(1, &pitShipTex_); pitShipTex_ = 0; }
    if (pitInsetTex_) { glDeleteTextures(1, &pitInsetTex_); pitInsetTex_ = 0; }
    if (!topRacer.rgba.empty()) pitShipTex_ = uploadTextureRGBA(topRacer, false);
    if (!inset.rgba.empty())    pitInsetTex_ = uploadTextureRGBA(inset, false);
}

void Renderer::drawRectSprite(GLuint tex, float x, float y, float w, float h, bool flipY, bool linearFilter) {
    if (!tex) return;
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    rectTexShader_.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    GLint f = linearFilter ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
    rectTexShader_.setInt("uTex", 0);
    rectTexShader_.setFloat("uAlpha", 1.0f);
    rectTexShader_.setInt("uFlipY", flipY ? 1 : 0);
    rectTexShader_.setVec4("uRect", x, y, w, h);
    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glDisable(GL_BLEND);
}

bool Renderer::saveBackbufferPNG(const std::string& outPath) const {
    if (winW_ <= 0 || winH_ <= 0) return false;
    std::vector<uint8_t> pixels(size_t(winW_) * size_t(winH_) * 4);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glReadPixels(0, 0, winW_, winH_, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    const size_t rowBytes = size_t(winW_) * 4;
    std::vector<uint8_t> flipped(pixels.size());
    for (int y = 0; y < winH_; ++y) {
        std::memcpy(flipped.data() + size_t(y) * rowBytes,
                    pixels.data() + size_t(winH_ - 1 - y) * rowBytes,
                    rowBytes);
    }
    return stbi_write_png(outPath.c_str(), winW_, winH_, 4, flipped.data(), int(rowBytes)) != 0;
}

void Renderer::uploadTrack(const TrackData& track, const std::vector<ColorRGB>& palette) {
    auto palColor = [&](int16_t rawCol) -> Vec3 {
        int idx = rawCol & 0x0F;
        if (idx >= 0 && idx < int(palette.size())) {
            return {palette[idx].r / 255.0f, palette[idx].g / 255.0f, palette[idx].b / 255.0f};
        }
        return {0.5f, 0.5f, 0.55f};
    };

    std::vector<TrackVertex> verts;
    const size_t n = track.segments.size();
    verts.reserve(n * 4 * 6);

    const bool isLoop = (track.trackIndex < 7);
    const size_t segCount = isLoop ? n : (n > 1 ? n - 1 : 0);

    auto classifyFace = [&](int segIdx, int faceIdx, int16_t rawCol) -> float {
        // Exact PD 0x11a6e..0x11ade flashing Red/Black pit-entry & pit-bay approach portals!
        if (track.trackIndex == 7 && (segIdx == 22 || segIdx == 23)) return 5.0f;
        if (track.trackIndex < 7 && faceIdx == 1 && segIdx == track.pitEntrySeg) return 5.0f;
        // Exact PD color 16 (0x10): Darkened Blackout Underground Tunnel (Champ3 seg 75..89, Pits seg 0..1)!
        if (rawCol == 16) return 6.0f;
        // Exact PD 0x20 | col (33,34,36,40): Tunnel entrance/exit portal markers!
        if (rawCol >= 32) return 4.0f;
        return float(faceIdx);
    };

    for (size_t i = 0; i < segCount; ++i) {
        const auto& s0 = track.segments[i];
        const auto& s1 = track.segments[(i + 1) % n];

        if (s0.faceColor[0] >= 0) {
            float ft = classifyFace(int(i), 0, s0.faceColor[0]);
            pushQuad(verts, s0.v[0], s0.v[1], s1.v[1], s1.v[0], palColor(s0.faceColor[0]), ft, float(i), float(i + 1));
        }
        if (s0.faceColor[1] >= 0) {
            float ft = classifyFace(int(i), 1, s0.faceColor[1]);
            pushQuad(verts, s0.v[1], s0.v[2], s1.v[2], s1.v[1], palColor(s0.faceColor[1]), ft, float(i), float(i + 1));
        }
        if (s0.faceColor[2] >= 0) {
            float ft = classifyFace(int(i), 2, s0.faceColor[2]);
            pushQuad(verts, s0.v[2], s0.v[3], s1.v[3], s1.v[2], palColor(s0.faceColor[2]), ft, float(i), float(i + 1));
        }
        if (s0.faceColor[3] >= 0) {
            float ft = classifyFace(int(i), 3, s0.faceColor[3]);
            // Match Left Wall UV layout: u=0 top rim -> u=1 bottom skirt, v=segment distance forward!
            pushQuad(verts, s0.v[0], s0.v[3], s1.v[3], s1.v[0], palColor(s0.faceColor[3]), ft, float(i), float(i + 1));
        }
    }

    trackVertCount_ = static_cast<GLsizei>(verts.size());
    glBindVertexArray(trackVao_);
    glBindBuffer(GL_ARRAY_BUFFER, trackVbo_);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(verts.size() * sizeof(TrackVertex)), verts.data(), GL_STATIC_DRAW);

    constexpr GLsizei stride = sizeof(TrackVertex);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(TrackVertex, px)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(TrackVertex, nx)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(TrackVertex, r)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(TrackVertex, u)));
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, stride, reinterpret_cast<void*>(offsetof(TrackVertex, faceType)));
    glBindVertexArray(0);

    // Build grounded delta-wing floor drop-shadow polygon (matId = 4.0)
    std::vector<ShipVertex> sv;
    const Vec3 sn = {   0.0f, 0.0f,  130.0f};
    const Vec3 swL= {-118.0f, 0.0f,  -95.0f};
    const Vec3 swR= { 118.0f, 0.0f,  -95.0f};
    const Vec3 srL= { -52.0f, 0.0f, -115.0f};
    const Vec3 srR= {  52.0f, 0.0f, -115.0f};
    pushShipTri(sv, sn, swL, srL, 4.0f);
    pushShipTri(sv, sn, srL, srR, 4.0f);
    pushShipTri(sv, sn, srR, swR, 4.0f);
    shadowVertCount_ = GLsizei(sv.size());
    glBindVertexArray(shadowVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shadowVbo_);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(sv.size() * sizeof(ShipVertex)), sv.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ShipVertex), reinterpret_cast<void*>(offsetof(ShipVertex, px)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ShipVertex), reinterpret_cast<void*>(offsetof(ShipVertex, nx)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(ShipVertex), reinterpret_cast<void*>(offsetof(ShipVertex, matId)));
    glBindVertexArray(0);
}

void Renderer::renderWorldPass(const TrackData& track,
                               const Vec3& camPos,
                               const Mat4& view,
                               const Mat4& proj,
                               const std::vector<ShipRenderInstance>& ships,
                               float timeSec,
                               float lightningFlash,
                               const RenderSettings& settings) {
    Mat4 viewProj = proj * view;
    Mat4 invVP = invertMat4(viewProj);

    // 1. Sky Dome
    glDisable(GL_DEPTH_TEST);
    skyShader_.use();
    skyShader_.setMat4("uInvViewProj", invVP.m);
    skyShader_.setVec3("uCamPos", camPos.x, camPos.y, camPos.z);
    skyShader_.setVec3("uSunDir", track.theme.sunDir.x, track.theme.sunDir.y, track.theme.sunDir.z);
    skyShader_.setVec3("uSunColor", track.theme.sunColor.x, track.theme.sunColor.y, track.theme.sunColor.z);
    skyShader_.setVec3("uSkyTop", track.theme.skyTop.x, track.theme.skyTop.y, track.theme.skyTop.z);
    skyShader_.setVec3("uSkyHorizon", track.theme.skyHorizon.x, track.theme.skyHorizon.y, track.theme.skyHorizon.z);
    skyShader_.setFloat("uTime", timeSec);
    skyShader_.setFloat("uStormIntensity", settings.stormEnabled ? 1.0f : 0.0f);
    skyShader_.setFloat("uLightningFlash", lightningFlash);
    skyShader_.setInt("uModernMode", settings.modernMode ? 1 : 0);
    skyShader_.setInt("uHdTextures", settings.hdTextures ? 1 : 0);
    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    // 2. 3D Track Geometry
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    trackShader_.use();
    trackShader_.setMat4("uViewProj", viewProj.m);
    trackShader_.setVec3("uCamPos", camPos.x, camPos.y, camPos.z);
    trackShader_.setVec3("uSunDir", track.theme.sunDir.x, track.theme.sunDir.y, track.theme.sunDir.z);
    trackShader_.setVec3("uSunColor", track.theme.sunColor.x, track.theme.sunColor.y, track.theme.sunColor.z);
    trackShader_.setVec3("uSkyTop", track.theme.skyTop.x, track.theme.skyTop.y, track.theme.skyTop.z);
    trackShader_.setVec3("uSkyHorizon", track.theme.skyHorizon.x, track.theme.skyHorizon.y, track.theme.skyHorizon.z);
    trackShader_.setVec3("uFogColor", track.theme.fogColor.x, track.theme.fogColor.y, track.theme.fogColor.z);
    trackShader_.setFloat("uFogDensity", track.theme.fogDensity);
    trackShader_.setFloat("uTime", timeSec);
    trackShader_.setFloat("uStormIntensity", settings.stormEnabled ? 1.0f : 0.0f);
    trackShader_.setFloat("uLightningFlash", lightningFlash);
    trackShader_.setInt("uModernMode", settings.modernMode ? 1 : 0);
    trackShader_.setInt("uHdTextures", settings.hdTextures ? 1 : 0);
    glBindVertexArray(trackVao_);
    glDrawArrays(GL_TRIANGLES, 0, trackVertCount_);

    // 3. Rival Floor Drop Shadows + 3D Rival Hover-Racers
    if (!ships.empty() && shipVertCount_ > 0) {
        shipShader_.use();
        shipShader_.setMat4("uViewProj", viewProj.m);
        shipShader_.setVec3("uCamPos", camPos.x, camPos.y, camPos.z);
        shipShader_.setVec3("uSunDir", track.theme.sunDir.x, track.theme.sunDir.y, track.theme.sunDir.z);
        shipShader_.setVec3("uSunColor", track.theme.sunColor.x, track.theme.sunColor.y, track.theme.sunColor.z);
        shipShader_.setVec3("uSkyTop", track.theme.skyTop.x, track.theme.skyTop.y, track.theme.skyTop.z);
        shipShader_.setVec3("uSkyHorizon", track.theme.skyHorizon.x, track.theme.skyHorizon.y, track.theme.skyHorizon.z);
        shipShader_.setVec3("uFogColor", track.theme.fogColor.x, track.theme.fogColor.y, track.theme.fogColor.z);
        shipShader_.setFloat("uFogDensity", track.theme.fogDensity);
        shipShader_.setInt("uModernMode", settings.modernMode ? 1 : 0);
        shipShader_.setInt("uHdTextures", settings.hdTextures ? 1 : 0);

        // 3a. Grounded Drop Shadows directly on the track floor underneath each rival!
        if (shadowVertCount_ > 0) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            glBindVertexArray(shadowVao_);
            for (const auto& s : ships) {
                Mat4 shModel = makeShipModelMatrix(s.shadowPos, s.fwd, s.shadowUp);
                shipShader_.setMat4("uModel", shModel.m);
                glDrawArrays(GL_TRIANGLES, 0, shadowVertCount_);
            }
            glDepthMask(GL_TRUE);
            glDisable(GL_BLEND);
        }

        // 3b. 3D Hover-Racer Hulls & Glowing Plasma Thrusters
        glBindVertexArray(shipVao_);
        for (const auto& s : ships) {
            Mat4 model = makeShipModelMatrix(s.pos, s.fwd, s.up);
            shipShader_.setMat4("uModel", model.m);
            shipShader_.setVec3("uPrimaryColor", s.primaryColor.x, s.primaryColor.y, s.primaryColor.z);
            shipShader_.setVec3("uAccentColor", s.accentColor.x, s.accentColor.y, s.accentColor.z);
            shipShader_.setFloat("uThrustGlow", s.thrustGlow);
            glDrawArrays(GL_TRIANGLES, 0, shipVertCount_);
        }
    }
    glBindVertexArray(0);

    // Build grounded delta-wing floor drop-shadow polygon (matId = 4.0)
    std::vector<ShipVertex> sv;
    const Vec3 sn = {   0.0f, 0.0f,  130.0f};
    const Vec3 swL= {-118.0f, 0.0f,  -95.0f};
    const Vec3 swR= { 118.0f, 0.0f,  -95.0f};
    const Vec3 srL= { -52.0f, 0.0f, -115.0f};
    const Vec3 srR= {  52.0f, 0.0f, -115.0f};
    pushShipTri(sv, sn, swL, srL, 4.0f);
    pushShipTri(sv, sn, srL, srR, 4.0f);
    pushShipTri(sv, sn, srR, swR, 4.0f);
    shadowVertCount_ = GLsizei(sv.size());
    glBindVertexArray(shadowVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shadowVbo_);
    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(sv.size() * sizeof(ShipVertex)), sv.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(ShipVertex), reinterpret_cast<void*>(offsetof(ShipVertex, px)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(ShipVertex), reinterpret_cast<void*>(offsetof(ShipVertex, nx)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, sizeof(ShipVertex), reinterpret_cast<void*>(offsetof(ShipVertex, matId)));
    glBindVertexArray(0);
}

void Renderer::renderFrame(const TrackData& track,
                           const Vec3& camPos,
                           const Vec3& camFwd,
                           const Vec3& camUp,
                           const std::vector<ShipRenderInstance>& ships,
                           const HudTelemetry& hud,
                           float timeSec,
                           float speedNorm,
                           float lightningFlash,
                           const RenderSettings& settings,
                           GLuint backgroundArtTex,
                           const std::function<void(HudRenderer&)>& menuRenderCb,
                           const PitRenderState* pitState) {
    int targetW = settings.modernMode ? winW_ : 320;
    int targetH = settings.modernMode ? winH_ : 200;
    createFBO(targetW, targetH);

    // Pre-pass: Live 3D Rear-View Mirror FBO (when 3D world & cockpit are visible!)
    if (backgroundArtTex == 0 && settings.showCockpit) {
        int mw = settings.modernMode ? 232 : 58;
        int mh = settings.modernMode ? 132 : 33;
        createMirrorFBO(mw, mh);
        glBindFramebuffer(GL_FRAMEBUFFER, mirrorFbo_);
        glViewport(0, 0, mirrorW_, mirrorH_);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        Mat4 mirrorProj = Mat4::perspective(68.0f * PI / 180.0f, float(mirrorW_) / float(mirrorH_), 15.0f, 25000.0f);
        mirrorProj.m[0] = -mirrorProj.m[0]; // Horizontal mirror flip!
        Mat4 mirrorView = Mat4::lookAt(camPos, camPos - camFwd * 200.0f, camUp);
        renderWorldPass(track, camPos, mirrorView, mirrorProj, ships, timeSec, lightningFlash, settings);
    }

    // Main Scene FBO Pass
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glViewport(0, 0, fboW_, fboH_);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (backgroundArtTex != 0) {
        glDisable(GL_DEPTH_TEST);
        overlayShader_.use();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, backgroundArtTex);
        overlayShader_.setInt("uTex", 0);
        overlayShader_.setFloat("uAlpha", 1.0f);
        overlayShader_.setInt("uFlipY", 1);
        glBindVertexArray(emptyVao_);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        // Authentic Animated Amiga RoboPit (PitBack + TopRacer0 gliding ship + Inset CRT monitor!)
        if (pitState && pitState->active) {
            if (pitShipTex_) {
                drawRectSprite(pitShipTex_, 96.0f, pitState->shipY, 128.0f, 102.0f, true, false);
            }
            if (pitState->showInset && pitInsetTex_) {
                drawRectSprite(pitInsetTex_, 180.0f, 22.0f, 104.0f, 44.0f, true, false);
                hudRenderer_.beginBatch();
                // Dark CRT screen inside Inset bezel + live red status text & green fuel gauge!
                hudRenderer_.pushRect(188.0f, 28.0f, 59.0f, 32.0f, 0.02f, 0.02f, 0.03f, 1.0f);
                if (!pitState->line1.empty()) hudRenderer_.pushText(191.0f, 32.0f, 0.85f, pitState->line1, 1.15f, 0.22f, 0.14f, 1.0f);
                if (!pitState->line2.empty()) hudRenderer_.pushText(191.0f, 41.0f, 0.85f, pitState->line2, 1.15f, 0.85f, 0.22f, 1.0f);
                if (!pitState->line3.empty()) hudRenderer_.pushText(191.0f, 50.0f, 0.85f, pitState->line3, 0.35f, 1.10f, 0.45f, 1.0f);
                // Live Fuel Gauge inside Inset (right side)
                hudRenderer_.pushRect(263.0f, 42.0f, 6.0f, 18.0f, 0.05f, 0.05f, 0.07f, 1.0f);
                float fh = std::clamp(pitState->fuel, 0.0f, 1.0f) * 16.0f;
                if (fh > 0.5f) hudRenderer_.pushRect(264.0f, 59.0f - fh, 4.0f, fh, 0.15f, 1.10f, 0.25f, 1.0f);
                hudRenderer_.endBatch();
            }
            // Live Top LED Bar on PitBack (LAPS, ET, LT — exact match to winuae_1.mp4!)
            hudRenderer_.beginBatch();
            hudRenderer_.pushRect(12.0f, 3.0f, 84.0f, 11.0f, 0.02f, 0.02f, 0.03f, 1.0f);
            hudRenderer_.pushRect(123.0f, 3.0f, 84.0f, 11.0f, 0.02f, 0.02f, 0.03f, 1.0f);
            hudRenderer_.pushRect(218.0f, 3.0f, 88.0f, 11.0f, 0.02f, 0.02f, 0.03f, 1.0f);
            char lb[24], eb[24], ltb[24];
            std::snprintf(lb, sizeof(lb), "LAPS: %02d", pitState->lapsLeft);
            int et = int(std::max(0.0f, pitState->elapsedSec) * 10.0f);
            int lt = int(std::max(0.0f, pitState->lapSec) * 10.0f);
            std::snprintf(eb, sizeof(eb), "ET:%02d:%02d.%d", (et/600)%100, (et/10)%60, et%10);
            std::snprintf(ltb, sizeof(ltb), "LT:%02d:%02d.%d", (lt/600)%100, (lt/10)%60, lt%10);
            hudRenderer_.pushText(16.0f, 5.5f, 1.1f, lb, 1.15f, 0.20f, 0.12f, 1.0f);
            hudRenderer_.pushText(127.0f, 5.5f, 1.1f, eb, 1.15f, 0.20f, 0.12f, 1.0f);
            hudRenderer_.pushText(222.0f, 5.5f, 1.1f, ltb, 1.15f, 0.20f, 0.12f, 1.0f);
            hudRenderer_.endBatch();
        }
    } else {
        float aspect = settings.modernMode ? (float(winW_) / float(std::max(winH_, 1))) : (4.0f / 3.0f);
        Mat4 proj = Mat4::perspective(62.0f * PI / 180.0f, aspect, 15.0f, 35000.0f);
        Mat4 view = Mat4::lookAt(camPos, camPos + camFwd * 200.0f, camUp);
        renderWorldPass(track, camPos, view, proj, ships, timeSec, lightningFlash, settings);

        // Storm Lightning Bolt BOBs (LTNGLT / LTNGRT) flashing in sky during storms!
        if (settings.stormEnabled && lightningFlash > 0.35f) {
            int boltIdx = (int(timeSec * 3.0f) & 1);
            float bx = boltIdx ? 235.0f : 52.0f;
            drawRectSprite(ltngTex_[boltIdx], bx, 18.0f, 32.0f, 56.0f, true, false);
        }

        // Cockpit Overlay + Authentic Top Rear-View Mirror + Animated Joystick + BOBs!
        if (settings.showCockpit && cockpitTex_ != 0) {
            glDisable(GL_DEPTH_TEST);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            overlayShader_.use();
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, cockpitTex_);
            overlayShader_.setInt("uTex", 0);
            overlayShader_.setFloat("uAlpha", 1.0f);
            overlayShader_.setInt("uFlipY", 1);
            glBindVertexArray(emptyVao_);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glDisable(GL_BLEND);

            // Live 3D Rear-View Mirror in authentic center-top bezel (x=144, y=156, w=32, h=12) right above the joystick!
            drawRectSprite(mirrorColorTex_, 144.0f, 156.0f, 32.0f, 12.0f, false, settings.modernMode);

            // Optional Large Rear-View Mirror in the right MFD bay (x=188, y=160, w=58, h=33)
            if (hud.largeMirrorMode) {
                drawRectSprite(mirrorColorTex_, 188.0f, 160.0f, 58.0f, 33.0f, false, settings.modernMode);
            }

            // Original Amiga Damage Schematic BOB (DAMG0..DAMG56) when ship has wing/nose damage
            if (hud.bobDamageIdx > 0 && hud.bobDamageIdx < 8 && damgTex_[hud.bobDamageIdx]) {
                drawRectSprite(damgTex_[hud.bobDamageIdx], 110.0f, 178.0f, 32.0f, 19.0f, true, false);
            }

            // Original Amiga Animated Cockpit Joystick (JOY0..JOY4) in the bottom-center recess!
            // bob_14 (index 2) is the crisp upright center stick with red fire button!
            int joyFrame = 2;
            if (hud.stickX < -0.55f)      joyFrame = 0;
            else if (hud.stickX < -0.15f) joyFrame = 1;
            else if (hud.stickX > 0.55f)  joyFrame = 4;
            else if (hud.stickX > 0.15f)  joyFrame = 3;
            float jx = 154.0f + hud.stickX * 4.0f;
            float jy = 178.0f - hud.stickY * 2.0f;
            drawRectSprite(joyTex_[joyFrame], jx, jy, 16.0f, 22.0f, true, false);
        }

        // Live LED Telemetry, Authentic MFD, and Starting Gantry Frame
        hudRenderer_.renderHud(hud, settings.showCockpit, settings.modernMode);

        // Original Amiga Starting Lights BOB (STARTLT0..STARTLT7) inside the upper-right gantry inset!
        if (!hud.autopilot && (hud.phase == RacePhase::Countdown || (hud.phase == RacePhase::Racing && hud.elapsedSec < 0.85f))) {
            int ltIdx = 0;
            if (hud.phase == RacePhase::Countdown) {
                float progress = std::clamp(1.0f - (hud.countdownSec / 2.8f), 0.0f, 0.99f);
                ltIdx = std::clamp(int(progress * 6.0f), 0, 5);
            } else {
                ltIdx = 7; // GO!
            }
            if (hud.phase == RacePhase::Countdown && startLtTex_[ltIdx]) {
                drawRectSprite(startLtTex_[ltIdx], 224.0f, 40.0f, 72.0f, 10.0f, true, false);
            }
        }

        // Original Amiga Waving Checkered Flag BOB (FLAG1..FLAG3) inside right MFD upon race finish!
        if (settings.showCockpit && !hud.largeMirrorMode && hud.phase == RacePhase::Finished) {
            int fIdx = int(timeSec * 8.0f) % 3;
            if (flagTex_[fIdx]) {
                drawRectSprite(flagTex_[fIdx], 188.0f, 160.0f, 58.0f, 33.0f, true, false);
            }
        }
    }

    // Optional Menu / Pause / Settings UI Overlay (inside FBO so CRT & Bloom apply naturally!)
    if (menuRenderCb) {
        menuRenderCb(hudRenderer_);
    }

    // Final Fullscreen GLSL Post-Processing Pass -> Backbuffer
    // (Full widescreen in Modern HD; authentic 4:3 Amiga viewport with crisp black pillarboxes in Retro!)
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_DEPTH_TEST);
    glViewport(0, 0, winW_, winH_);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    int vpX = 0, vpY = 0, vpW = winW_, vpH = winH_;
    computePresentViewport(settings.modernMode, winW_, winH_, vpX, vpY, vpW, vpH);
    glViewport(vpX, vpY, vpW, vpH);

    const auto& post = postShaders_[int(settings.postPreset)];
    post.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, fboColorTex_);
    GLint magFilter = settings.modernMode ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magFilter);

    post.setInt("uSceneTex", 0);
    post.setVec2("uResolution", float(vpW), float(vpH));
    post.setFloat("uTime", timeSec);
    post.setFloat("uSpeed", speedNorm);

    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

} // namespace pd
