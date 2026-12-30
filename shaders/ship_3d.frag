#version 330 core
in vec3 vWorldPos;
in vec3 vNormal;
in float vMatId; // 0=primary hull, 1=accent wings, 2=canopy glass, 3=thruster glow, 4=floor drop shadow

uniform vec3  uCamPos;
uniform vec3  uSunDir;
uniform vec3  uSunColor;
uniform vec3  uSkyTop;
uniform vec3  uSkyHorizon;
uniform vec3  uFogColor;
uniform float uFogDensity;
uniform vec3  uPrimaryColor;
uniform vec3  uAccentColor;
uniform float uThrustGlow;
uniform int   uModernMode;
uniform int   uHdTextures;

out vec4 FragColor;

float hash31(vec3 p) {
    p = fract(p * 0.1031);
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

void main() {
    // Grounded drop shadow projected on the track floor underneath each rival ship
    if (vMatId > 3.5) {
        float dist = length(uCamPos - vWorldPos);
        float fade = exp(-pow(dist * uFogDensity * 0.85, 2.0));
        FragColor = vec4(0.02, 0.02, 0.03, (uModernMode != 0 ? 0.58 : 0.72) * fade);
        return;
    }

    vec3 baseCol = uPrimaryColor;
    vec3 emissive = vec3(0.0);
    if (vMatId > 0.5 && vMatId < 1.5) {
        baseCol = uAccentColor;
    } else if (vMatId >= 1.5 && vMatId < 2.5) {
        baseCol = vec3(0.05, 0.10, 0.18);
    } else if (vMatId >= 2.5) {
        // Warm yellow-orange plasma thruster glow matching the iconic Powerdrome rear exhaust
        baseCol = vec3(1.0, 0.85, 0.30);
        emissive = vec3(1.85, 1.25, 0.38) * uThrustGlow;
    }

    if (uModernMode == 0) {
        FragColor = vec4(clamp(baseCol + emissive * 0.35, 0.0, 1.0), 1.0);
        return;
    }

    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 L = normalize(uSunDir);
    vec3 H = normalize(L + V);

    // Procedural brushed hull micro-panels when HD Textures are ON
    float panelShade = 1.0;
    if (uHdTextures != 0 && vMatId < 1.5) {
        vec3 p = vWorldPos * 0.035;
        float seam = smoothstep(0.46, 0.495, abs(fract(p.x) - 0.5))
                   + smoothstep(0.46, 0.495, abs(fract(p.z) - 0.5));
        float grain = hash31(floor(vWorldPos * 0.35));
        panelShade = (0.90 + 0.14 * grain) * mix(1.0, 0.65, clamp(seam, 0.0, 1.0));
    }

    float ndotl = max(dot(N, L), 0.0);
    float specPow = (vMatId >= 1.5 && vMatId < 2.5) ? 128.0 : (uHdTextures != 0 ? 64.0 : 40.0);
    float spec  = pow(max(dot(N, H), 0.0), specPow);
    float fres  = pow(1.0 - max(dot(N, V), 0.0), 3.0);

    vec3 ambient = mix(uFogColor * 0.35, uSkyTop * 0.62 + vec3(0.18), 0.5 + 0.5 * N.y);
    vec3 lit = (baseCol * panelShade) * (ambient + uSunColor * ndotl * 1.32)
             + uSunColor * spec * ((vMatId >= 1.5 && vMatId < 2.5) ? 1.15 : 0.78)
             + uSkyHorizon * fres * 0.48
             + emissive;

    float dist = length(uCamPos - vWorldPos);
    float fogFactor = 1.0 - exp(-pow(dist * uFogDensity, 2.0));
    FragColor = vec4(mix(lit, uFogColor, clamp(fogFactor, 0.0, 0.92)), 1.0);
}
