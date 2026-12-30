#version 330 core
in vec2 vNDC;

uniform mat4  uInvViewProj;
uniform vec3  uCamPos;
uniform vec3  uSunDir;
uniform vec3  uSunColor;
uniform vec3  uSkyTop;
uniform vec3  uSkyHorizon;
uniform float uTime;
uniform float uStormIntensity;
uniform float uLightningFlash;
uniform int   uModernMode;
uniform int   uHdTextures;

out vec4 FragColor;

float hash21(vec2 p) {
    p = fract(p * vec2(127.1, 311.7));
    p += dot(p, p + 34.23);
    return fract(p.x * p.y);
}

float vnoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1.0, 0.0)), f.x),
               mix(hash21(i + vec2(0.0, 1.0)), hash21(i + vec2(1.0, 1.0)), f.x), f.y);
}

float fbmClouds(vec2 p) {
    float v = 0.0;
    float a = 0.5;
    for (int i = 0; i < 4; ++i) {
        v += a * vnoise(p);
        p = p * 2.05 + vec2(13.7, 29.1);
        a *= 0.5;
    }
    return v;
}

void main() {
    vec4 farPt = uInvViewProj * vec4(vNDC, 1.0, 1.0);
    vec3 dir = normalize(farPt.xyz / farPt.w - uCamPos);

    if (uModernMode == 0) {
        // Authentic Amiga Powerdrome split horizon: Color 5 sky blue above, dark ground below
        vec3 col = (dir.y >= 0.0) ? vec3(0.0, 0.44, 0.94) : vec3(0.125, 0.125, 0.125);
        col = mix(col, vec3(1.0), uLightningFlash * 0.8);
        FragColor = vec4(col, 1.0);
        return;
    }

    float h = clamp(dir.y, -1.0, 1.0);
    vec3 sky;
    if (h >= 0.0) {
        sky = mix(uSkyHorizon, uSkyTop, pow(h, 0.55));
        // Planetary sun disc + atmospheric Mie halo
        vec3 sunD = normalize(uSunDir);
        float sunAmt = max(dot(dir, sunD), 0.0);
        sky += uSunColor * pow(sunAmt, 16.0) * 0.45;
        sky += uSunColor * pow(sunAmt, 320.0) * 2.2;

        // Procedural high-altitude planetary cloud deck when HD Textures are ON!
        if (uHdTextures != 0 && h > 0.015) {
            vec2 cloudUV = dir.xz / (h + 0.18) * 1.45 + vec2(uTime * 0.018, uTime * 0.009);
            float c = fbmClouds(cloudUV);
            float thresh = mix(0.48, 0.30, uStormIntensity);
            float cloudMask = smoothstep(thresh, thresh + 0.34, c) * smoothstep(0.015, 0.18, h);
            vec3 cloudLight = mix(uSkyHorizon * 0.92 + vec3(0.18), uSunColor * 1.15, pow(sunAmt, 4.0) * 0.6);
            vec3 cloudDark  = mix(uSkyTop * 0.45, vec3(0.14, 0.16, 0.22), uStormIntensity);
            vec3 cloudCol   = mix(cloudDark, cloudLight, smoothstep(0.35, 0.85, c));
            sky = mix(sky, cloudCol, cloudMask * mix(0.58, 0.88, uStormIntensity));
        }
    } else {
        // Distant planetary surface below the elevated track
        vec3 groundNear = uSkyHorizon * 0.42;
        vec3 groundFar  = uSkyTop * 0.20 + vec3(0.03, 0.03, 0.05);
        sky = mix(groundNear, groundFar, pow(-h, 0.45));
    }

    sky = mix(sky, vec3(0.95, 0.98, 1.0), uLightningFlash * 0.65);
    FragColor = vec4(sky, 1.0);
}
