#pragma once
#include "assets/iff_ilbm.hpp"
#include "assets/track_loader.hpp"
#include "game/race_sim.hpp"
#include "math3d.hpp"
#include "render/gl_loader.hpp"
#include "render/hud_renderer.hpp"
#include "render/shader.hpp"
#include <array>
#include <functional>
#include <string>
#include <vector>

namespace pd {

enum class PostShaderPreset : int {
    BloomAcesFxaa  = 0,
    SciFiOverdrive = 1,
    CrtLottes      = 2,
    AmigaDither    = 3,
    Passthrough    = 4,
    Count          = 5
};

const char* postShaderName(PostShaderPreset p);

struct PitRenderState {
    bool active = false;
    float shipY = 48.0f;       // TopRacer0 vertical position in 320x200 virtual coords (195 -> 48 -> -95)
    bool showInset = true;     // '*' toggles Inset monitor on/off
    float fuel = 1.0f;
    float pitTimerSec = 0.0f;
    std::string line1;
    std::string line2;
    std::string line3;
    int lapsLeft = 3;
    float elapsedSec = 0.0f;
    float lapSec = 0.0f;
};

struct RenderSettings {
    bool modernMode = true;       // true = HD 3D GPU + lighting/fog/rails, false = Authentic 320x200 16-col flat
    bool hdTextures = true;       // true = Procedural GLSL bump-mapped wall/floor/ship/sky HD textures
    bool showCockpit = true;      // Overlay COCKPIT / custom PNG + live gauges & rear-view mirror
    bool stormEnabled = false;    // Dynamic weather storm + lightning flashes
    PostShaderPreset postPreset = PostShaderPreset::BloomAcesFxaa;
};

class Renderer {
public:
    bool init(const std::string& shaderDir, int width, int height);
    void shutdown();
    void resize(int width, int height);
    bool reloadShaders();

    // Build GPU vertex mesh for a decoded Powerdrome .Trk track using the authentic 16-color Amiga palette
    void uploadTrack(const TrackData& track, const std::vector<ColorRGB>& palette);

    // Upload 2D texture (original IFF ILBM or user custom HD PNG)
    GLuint uploadTextureRGBA(const ImageRGBA& img, bool linearFilter);
    void setCockpitTexture(const ImageRGBA& img, bool isCustomOverride);
    void setCockpitBobSprites(const std::vector<ImageRGBA>& boblibSprites,
                              const std::vector<ColorRGB>& cockpitPalette = {});
    void setPitBobSprites(const ImageRGBA& topRacer, const ImageRGBA& inset);

    // Save current default framebuffer (backbuffer) as PNG
    bool saveBackbufferPNG(const std::string& outPath) const;

    // Compute active presentation viewport (full window in Modern HD, authentic 4:3 pillarboxed in Original Amiga Retro)
    static void computePresentViewport(bool modernMode, int winW, int winH, int& outX, int& outY, int& outW, int& outH);

    // Render 3D track + 3D rival ships + live 3D Rear-View Mirror + cockpit + LED HUD + optional Menu UI + GLSL PostFX
    void renderFrame(const TrackData& track,
                     const Vec3& camPos,
                     const Vec3& camFwd,
                     const Vec3& camUp,
                     const std::vector<ShipRenderInstance>& ships,
                     const HudTelemetry& hud,
                     float timeSec,
                     float speedNorm,
                     float lightningFlash,
                     const RenderSettings& settings,
                     GLuint backgroundArtTex = 0,
                     const std::function<void(HudRenderer&)>& menuRenderCb = nullptr,
                     const PitRenderState* pitState = nullptr);

private:
    bool createFBO(int w, int h);
    void destroyFBO();
    bool createMirrorFBO(int w, int h);
    void destroyMirrorFBO();
    void buildShipMesh();

    void renderWorldPass(const TrackData& track,
                         const Vec3& camPos,
                         const Mat4& view,
                         const Mat4& proj,
                         const std::vector<ShipRenderInstance>& ships,
                         float timeSec,
                         float lightningFlash,
                         const RenderSettings& settings);

    std::string shaderDir_;
    int winW_ = 1280;
    int winH_ = 720;
    int fboW_ = 0;
    int fboH_ = 0;
    int mirrorW_ = 0;
    int mirrorH_ = 0;

    GLuint fbo_ = 0;
    GLuint fboColorTex_ = 0;
    GLuint fboDepthRb_ = 0;

    GLuint mirrorFbo_ = 0;
    GLuint mirrorColorTex_ = 0;
    GLuint mirrorDepthRb_ = 0;

    GLuint emptyVao_ = 0;
    GLuint trackVao_ = 0;
    GLuint trackVbo_ = 0;
    GLsizei trackVertCount_ = 0;

    GLuint shipVao_ = 0;
    GLuint shipVbo_ = 0;
    GLsizei shipVertCount_ = 0;

    GLuint shadowVao_ = 0;
    GLuint shadowVbo_ = 0;
    GLsizei shadowVertCount_ = 0;

    GLuint cockpitTex_ = 0;
    std::array<GLuint, 5> joyTex_{};      // bob_12..16 (JOY0..JOY4)
    std::array<GLuint, 8> startLtTex_{};  // bob_26..33 (STARTLT0..STARTLT7)
    std::array<GLuint, 8> damgTex_{};     // bob_03..10 (DAMG0..DAMG56)
    std::array<GLuint, 3> flagTex_{};     // bob_41..43 (FLAG1..FLAG3)
    std::array<GLuint, 2> ltngTex_{};     // bob_54..55 (LTNGLT, LTNGRT)
    GLuint pitShipTex_ = 0;               // PDBobs/TopRacer0
    GLuint pitInsetTex_ = 0;              // PDBobs/Inset

    void drawRectSprite(GLuint tex, float x, float y, float w, float h, bool flipY, bool linearFilter);

    ShaderProgram trackShader_;
    ShaderProgram shipShader_;
    ShaderProgram skyShader_;
    ShaderProgram overlayShader_;
    ShaderProgram rectTexShader_;
    std::array<ShaderProgram, int(PostShaderPreset::Count)> postShaders_;
    HudRenderer hudRenderer_;
};

} // namespace pd
