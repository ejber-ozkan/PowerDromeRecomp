#version 330 core
in vec2 vUV;
uniform sampler2D uTex;
uniform float uAlpha;
uniform int uFlipY;
out vec4 FragColor;

void main() {
    vec2 uv = (uFlipY != 0) ? vec2(vUV.x, 1.0 - vUV.y) : vUV;
    vec4 c = texture(uTex, uv);
    if (c.a < 0.05) discard;
    FragColor = vec4(c.rgb, c.a * uAlpha);
}
