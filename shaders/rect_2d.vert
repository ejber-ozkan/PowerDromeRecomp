#version 330 core
// Draws a textured quad inside an arbitrary rectangle in 320x200 virtual space
uniform vec4 uRect; // (x, y, w, h) in 320x200 virtual coordinates
out vec2 vUV;

void main() {
    vec2 corners[6] = vec2[](
        vec2(0.0, 0.0), vec2(1.0, 0.0), vec2(1.0, 1.0),
        vec2(0.0, 0.0), vec2(1.0, 1.0), vec2(0.0, 1.0)
    );
    vec2 c = corners[gl_VertexID];
    vUV = vec2(c.x, 1.0 - c.y);
    vec2 px = uRect.xy + c * uRect.zw;
    vec2 ndc = vec2(px.x / 160.0 - 1.0, 1.0 - px.y / 100.0);
    gl_Position = vec4(ndc, 0.0, 1.0);
}
