#version 330 core
// Modern HD Post-Processing: FXAA 3.11 (Public Domain, Timothy Lottes)
// + Kawase-style Multi-Tap HDR Bloom + ACES Filmic Tonemapping + Speed Chromatic Vignette
in vec2 vUV;
uniform sampler2D uSceneTex;
uniform vec2 uResolution;
uniform float uTime;
uniform float uSpeed; // 0..1 normalized velocity
out vec4 FragColor;

float luma(vec3 rgb) {
    return dot(rgb, vec3(0.299, 0.587, 0.114));
}

vec3 sampleFXAA(vec2 uv, vec2 invRes) {
    vec3 rgbNW = texture(uSceneTex, uv + vec2(-1.0, -1.0) * invRes).rgb;
    vec3 rgbNE = texture(uSceneTex, uv + vec2( 1.0, -1.0) * invRes).rgb;
    vec3 rgbSW = texture(uSceneTex, uv + vec2(-1.0,  1.0) * invRes).rgb;
    vec3 rgbSE = texture(uSceneTex, uv + vec2( 1.0,  1.0) * invRes).rgb;
    vec3 rgbM  = texture(uSceneTex, uv).rgb;

    float lumaNW = luma(rgbNW), lumaNE = luma(rgbNE);
    float lumaSW = luma(rgbSW), lumaSE = luma(rgbSE), lumaM = luma(rgbM);
    float lumaMin = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
    float lumaMax = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));

    vec2 dir;
    dir.x = -((lumaNW + lumaNE) - (lumaSW + lumaSE));
    dir.y =  ((lumaNW + lumaSW) - (lumaNE + lumaSE));

    float dirReduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * 0.03125, 1.0 / 128.0);
    float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
    dir = clamp(dir * rcpDirMin, vec2(-8.0), vec2(8.0)) * invRes;

    vec3 rgbA = 0.5 * (texture(uSceneTex, uv + dir * (1.0/3.0 - 0.5)).rgb +
                       texture(uSceneTex, uv + dir * (2.0/3.0 - 0.5)).rgb);
    vec3 rgbB = rgbA * 0.5 + 0.25 * (texture(uSceneTex, uv + dir * -0.5).rgb +
                                     texture(uSceneTex, uv + dir *  0.5).rgb);
    float lumaB = luma(rgbB);
    return (lumaB < lumaMin || lumaB > lumaMax) ? rgbA : rgbB;
}

vec3 acesFilm(vec3 x) {
    const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec2 invRes = 1.0 / max(uResolution, vec2(1.0));
    vec2 fromCenter = vUV - 0.5;
    float dist2 = dot(fromCenter, fromCenter);

    // Subtle speed-reactive chromatic dispersion at screen edges
    float ca = 0.0022 * uSpeed * dist2;
    vec3 base;
    base.r = sampleFXAA(vUV + fromCenter * ca, invRes).r;
    base.g = sampleFXAA(vUV, invRes).g;
    base.b = sampleFXAA(vUV - fromCenter * ca, invRes).b;

    // 13-tap dual-radius HDR bloom for emissive track rails, tunnel lights, and sun
    vec3 bloom = vec3(0.0);
    const vec2 offs[8] = vec2[](
        vec2( 1.0,  0.0), vec2(-1.0,  0.0), vec2( 0.0,  1.0), vec2( 0.0, -1.0),
        vec2( 0.7,  0.7), vec2(-0.7,  0.7), vec2( 0.7, -0.7), vec2(-0.7, -0.7)
    );
    for (int i = 0; i < 8; ++i) {
        vec3 s1 = texture(uSceneTex, vUV + offs[i] * invRes * 3.5).rgb;
        vec3 s2 = texture(uSceneTex, vUV + offs[i] * invRes * 9.0).rgb;
        bloom += max(s1 - vec3(0.82), vec3(0.0)) * 0.085;
        bloom += max(s2 - vec3(0.75), vec3(0.0)) * 0.065;
    }

    vec3 hdr = base + bloom * 0.95;
    // Speed vignette
    float vig = 1.0 - dist2 * (0.28 + 0.25 * uSpeed);
    hdr *= clamp(vig, 0.55, 1.0);

    vec3 mapped = acesFilm(hdr);
    mapped = pow(mapped, vec3(1.0 / 2.2));
    FragColor = vec4(mapped, 1.0);
}
