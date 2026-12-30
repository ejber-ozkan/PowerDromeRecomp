#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aColor;
layout(location = 3) in vec2 aUV;
layout(location = 4) in float aFaceType; // 0=roof, 1=leftWall, 2=floor, 3=rightWall, 4=special

uniform mat4 uViewProj;

out vec3 vWorldPos;
out vec3 vNormal;
out vec3 vColor;
out vec2 vUV;
out float vFaceType;

void main() {
    vWorldPos = aPos;
    vNormal   = aNormal;
    vColor    = aColor;
    vUV       = aUV;
    vFaceType = aFaceType;
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
