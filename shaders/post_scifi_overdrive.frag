#version 330 core
// Sci-Fi Overdrive Post-Processing Shader (Original GLSL / Public Domain ACES Fit)
// Combines Contrast-Adaptive Sharpening (CAS), Dual-Radius HDR Bloom,
// Speed-Reactive Edge Chromatic Dispersion, and Vibrant ACES Filmic Tone Mapping.
in vec2 vUV;
uniform sampler2D uSceneTex;
uniform vec2 uResolution;
uniform float uTime;
uniform float uSpeed;
out vec4 FragColor;

vec3 acesFilm(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec2 px = 1.0 / max(uResolution, vec2(1.0));
    vec2 fromCenter = vUV - vec2(0.5);
    float edgeDist = length(fromCenter);

    // Subtle speed-reactive radial chromatic dispersion on outer 3D viewport edges
    // (disabled on cockpit bottom strip y < 0.25 so HUD/cockpit stays razor-sharp!)
    float speedEdge = smoothstep(0.28, 0.72, edgeDist) * smoothstep(0.24, 0.34, vUV.y) * uSpeed;
    vec2 caOff = fromCenter * speedEdge * 0.0045;
    vec3 cCenter;
    cCenter.r = texture(uSceneTex, vUV + caOff).r;
    cCenter.g = texture(uSceneTex, vUV).g;
    cCenter.b = texture(uSceneTex, vUV - caOff).b;

    // Lightweight Contrast-Adaptive Sharpening (makes procedural wall textures pop!)
    vec3 cN = texture(uSceneTex, vUV + vec2(0.0,  px.y)).rgb;
    vec3 cS = texture(uSceneTex, vUV + vec2(0.0, -px.y)).rgb;
    vec3 cE = texture(uSceneTex, vUV + vec2( px.x, 0.0)).rgb;
    vec3 cW = texture(uSceneTex, vUV + vec2(-px.x, 0.0)).rgb;
    vec3 minN = min(cCenter, min(min(cN, cS), min(cE, cW)));
    vec3 maxN = max(cCenter, max(max(cN, cS), max(cE, cW)));
    vec3 localAvg = (cN + cS + cE + cW) * 0.25;
    float sharpAmt = mix(0.32, 0.08, step(vUV.y, 0.24)); // crisp world, clean cockpit
    vec3 sharp = clamp(cCenter + (cCenter - localAvg) * sharpAmt, minN * 0.92, maxN * 1.08);

    // Dual-radius HDR Glow / Bloom on emissive rails, thrusters & ceiling lights
    vec3 bloom = vec3(0.0);
    const vec2 dirs[8] = vec2[8](
        vec2( 1, 0), vec2(-1, 0), vec2(0,  1), vec2(0, -1),
        vec2( 0.707,  0.707), vec2(-0.707,  0.707),
        vec2( 0.707, -0.707), vec2(-0.707, -0.707)
    );
    for (int i = 0; i < 8; ++i) {
        vec3 s1 = texture(uSceneTex, vUV + dirs[i] * px * 3.0).rgb;
        vec3 s2 = texture(uSceneTex, vUV + dirs[i] * px * 7.5).rgb;
        bloom += max(s1 - vec3(0.88), vec3(0.0)) * 0.075;
        bloom += max(s2 - vec3(0.95), vec3(0.0)) * 0.055;
    }

    vec3 hdr = sharp + bloom;

    // Gentle racing focus vignette + subtle vibrant contrast boost
    float vig = 1.0 - smoothstep(0.55, 1.18, edgeDist) * (0.14 + 0.10 * uSpeed);
    vec3 mapped = acesFilm(hdr * 1.06 * vig);

    // Subtle vibrance lift in modern sci-fi overdrive mode
    float luma = dot(mapped, vec3(0.2126, 0.7152, 0.0722));
    mapped = mix(vec3(luma), mapped, 1.12);

    FragColor = vec4(clamp(mapped, 0.0, 1.0), 1.0);
}
