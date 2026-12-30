#version 330 core
layout(location = 0) in vec2 aPos;   // Virtual 320x200 cockpit coordinates
layout(location = 1) in vec4 aColor; // RGBA (supports >1.0 HDR values for LED bloom!)

out vec4 vColor;

void main() {
    vec2 ndc = vec2(aPos.x / 160.0 - 1.0, 1.0 - aPos.y / 100.0);
    vColor = aColor;
    gl_Position = vec4(ndc, 0.0, 1.0);
}
