#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in float aMatId; // 0=primary hull, 1=accent stripe, 2=canopy glass, 3=thruster glow

uniform mat4 uModel;
uniform mat4 uViewProj;

out vec3 vWorldPos;
out vec3 vNormal;
out float vMatId;

void main() {
    vec4 wp = uModel * vec4(aPos, 1.0);
    vWorldPos = wp.xyz;
    vNormal   = normalize(mat3(uModel) * aNormal);
    vMatId    = aMatId;
    gl_Position = uViewProj * wp;
}
