#version 330 core
// HD-2D Retro-Modern: Ordered 4x4 Bayer Dithering into Amiga OCS/ECS 12-bit (4096-color RGB4) Gamut (CC0)
in vec2 vUV;
uniform sampler2D uSceneTex;
uniform vec2 uResolution;
uniform float uTime;
uniform float uSpeed;
out vec4 FragColor;

const float bayer4[16] = float[](
     0.0/16.0,  8.0/16.0,  2.0/16.0, 10.0/16.0,
    12.0/16.0,  4.0/16.0, 14.0/16.0,  6.0/16.0,
     3.0/16.0, 11.0/16.0,  1.0/16.0,  9.0/16.0,
    15.0/16.0,  7.0/16.0, 13.0/16.0,  5.0/16.0
);

vec3 acesFilm(vec3 x) {
    const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec3 col = acesFilm(texture(uSceneTex, vUV).rgb);
    col = pow(col, vec3(1.0 / 2.2));
    ivec2 px = ivec2(gl_FragCoord.xy / 2.0) & 3;
    float threshold = bayer4[px.y * 4 + px.x] - 0.5;
    // Quantize to 16 levels per channel (Amiga 12-bit 4096-color palette!)
    col = clamp(floor(col * 15.0 + threshold + 0.5) / 15.0, 0.0, 1.0);
    FragColor = vec4(col, 1.0);
}
