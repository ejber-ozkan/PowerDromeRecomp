#version 330 core
// Clean ACES Filmic Passthrough (CC0 / Public Domain Narkowicz ACES fit)
in vec2 vUV;
uniform sampler2D uSceneTex;
uniform vec2 uResolution;
uniform float uTime;
uniform float uSpeed;
out vec4 FragColor;

vec3 acesFilm(vec3 x) {
    const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec3 col = texture(uSceneTex, vUV).rgb;
    col = acesFilm(col);
    col = pow(col, vec3(1.0 / 2.2));
    FragColor = vec4(col, 1.0);
}
