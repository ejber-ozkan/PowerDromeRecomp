#version 330 core
// CRT-Lottes (Public Domain, Timothy Lottes) adapted for Amiga 1084S / 320x200 aesthetic
in vec2 vUV;
uniform sampler2D uSceneTex;
uniform vec2 uResolution;
uniform float uTime;
uniform float uSpeed;
out vec4 FragColor;

const vec2 kVirtualRes = vec2(320.0, 200.0);
const float kHardScan  = -7.0;
const float kHardPix   = -2.5;
const vec2  kWarp      = vec2(1.0 / 48.0, 1.0 / 36.0);
const float kMaskDark  = 0.65;
const float kMaskLight = 1.35;

float toLinear1(float c) { return (c <= 0.04045) ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4); }
vec3 toLinear(vec3 c) { return vec3(toLinear1(c.r), toLinear1(c.g), toLinear1(c.b)); }
float toSrgb1(float c) { return (c < 0.0031308) ? c * 12.92 : 1.055 * pow(c, 0.41666) - 0.055; }
vec3 toSrgb(vec3 c) { return vec3(toSrgb1(c.r), toSrgb1(c.g), toSrgb1(c.b)); }

vec3 fetch(vec2 pos, vec2 off) {
    pos = (floor(pos * kVirtualRes + off) + 0.5) / kVirtualRes;
    if (max(abs(pos.x - 0.5), abs(pos.y - 0.5)) > 0.5) return vec3(0.0);
    return toLinear(clamp(texture(uSceneTex, pos).rgb, 0.0, 1.0));
}

vec2 dist(vec2 pos) { pos = pos * kVirtualRes; return -((pos - floor(pos)) - vec2(0.5)); }
float gaus(float pos, float scale) { return exp2(scale * pos * pos); }

vec3 horz3(vec2 pos, float off) {
    vec3 b = fetch(pos, vec2(-1.0, off));
    vec3 c = fetch(pos, vec2( 0.0, off));
    vec3 d = fetch(pos, vec2( 1.0, off));
    float dst = dist(pos).x;
    float wb = gaus(dst - 1.0, kHardPix);
    float wc = gaus(dst + 0.0, kHardPix);
    float wd = gaus(dst + 1.0, kHardPix);
    return (b * wb + c * wc + d * wd) / (wb + wc + wd);
}

vec3 tri(vec2 pos) {
    vec3 a = horz3(pos, -1.0);
    vec3 b = horz3(pos,  0.0);
    vec3 c = horz3(pos,  1.0);
    float d = dist(pos).y;
    float wa = gaus(d - 1.0, kHardScan);
    float wb = gaus(d + 0.0, kHardScan);
    float wc = gaus(d + 1.0, kHardScan);
    return a * wa + b * wb + c * wc;
}

vec2 warpUV(vec2 pos) {
    pos = pos * 2.0 - 1.0;
    pos *= vec2(1.0 + (pos.y * pos.y) * kWarp.x, 1.0 + (pos.x * pos.x) * kWarp.y);
    return pos * 0.5 + 0.5;
}

vec3 apertureMask(vec2 fragCoord) {
    float x = fract(fragCoord.x / 3.0);
    vec3 m = vec3(kMaskDark);
    if (x < 0.333) m.r = kMaskLight;
    else if (x < 0.666) m.g = kMaskLight;
    else m.b = kMaskLight;
    return m;
}

void main() {
    vec2 pos = warpUV(vUV);
    if (pos.x < 0.0 || pos.x > 1.0 || pos.y < 0.0 || pos.y > 1.0) {
        FragColor = vec4(0.01, 0.01, 0.015, 1.0);
        return;
    }
    vec3 col = tri(pos) * apertureMask(gl_FragCoord.xy);
    FragColor = vec4(toSrgb(clamp(col * 1.15, 0.0, 1.0)), 1.0);
}
