#version 330 core
in vec3 vWorldPos;
in vec3 vNormal;
in vec3 vColor;
in vec2 vUV;
in float vFaceType; // 0=roof, 1=leftWall, 2=floor, 3=rightWall, 4=portal, 5=flashingPit, 6=blackoutTunnel

uniform vec3  uCamPos;
uniform vec3  uSunDir;
uniform vec3  uSunColor;
uniform vec3  uSkyTop;
uniform vec3  uSkyHorizon;
uniform vec3  uFogColor;
uniform float uFogDensity;
uniform float uTime;
uniform float uStormIntensity;
uniform float uLightningFlash;
uniform int   uModernMode; // 0 = Authentic Amiga 16-color flat, 1 = Modern HD PBR-lite
uniform int   uHdTextures; // 0 = Clean Smooth Modern, 1 = Procedural HD GLSL Materials & Bump Mapping

out vec4 FragColor;

// -----------------------------------------------------------------------------
// Pure-GLSL Procedural Texture & Micro-Surface Generators (Zero Image Assets!)
// -----------------------------------------------------------------------------
float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float valueNoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash21(i);
    float b = hash21(i + vec2(1.0, 0.0));
    float c = hash21(i + vec2(0.0, 1.0));
    float d = hash21(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float fbm(vec2 p) {
    float v = 0.0;
    float a = 0.5;
    for (int i = 0; i < 4; ++i) {
        v += a * valueNoise(p);
        p = p * 2.03 + vec2(17.1, 31.7);
        a *= 0.5;
    }
    return v;
}

// Compute screen-space bump-mapped surface normal from a procedural height field
vec3 perturbNormal(vec3 N, vec3 worldPos, float height, float strength) {
    vec3 dpdx = dFdx(worldPos);
    vec3 dpdy = dFdy(worldPos);
    float dhdx = dFdx(height);
    float dhdy = dFdy(height);
    vec3 r1 = cross(dpdy, N);
    vec3 r2 = cross(N, dpdx);
    float det = dot(dpdx, r1);
    if (abs(det) < 1e-6) return N;
    vec3 surfGrad = sign(det) * (dhdx * r1 + dhdy * r2);
    return normalize(abs(det) * N - surfGrad * strength);
}

void main() {
    // -------------------------------------------------------------------------
    // Exact PD Special Faces:
    //   5 = Flashing Red/Black Pit Portal (0x11a6e: toggles color 0 <-> 12!)
    //   6 = Darkened Blackout Underground Tunnel (color 16: Champ3 seg 75..89)
    // -------------------------------------------------------------------------
    if (uModernMode == 0) {
        vec3 col = vColor;
        if (vFaceType > 5.5) {
            // Pitch-black darkened underground section (Otyaka / Pits entry)
            col = vec3(0.0);
        } else if (vFaceType > 4.5) {
            // Authentic Amiga flashing Red (color 12) / Black (color 0) Pit Portal!
            float flashOn = step(0.5, fract(uTime * 3.5));
            col = mix(vec3(0.0), vec3(0.94, 0.0, 0.0), flashOn);
        }
        col = mix(col, vec3(1.0), uLightningFlash * 0.45);
        FragColor = vec4(col, 1.0);
        return;
    }

    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamPos - vWorldPos);
    if (dot(N, V) < 0.0) N = -N; // double-sided trough safety
    vec3 L = normalize(uSunDir);
    float dist = length(uCamPos - vWorldPos);
    float bumpFade = 1.0 / (1.0 + dist * 0.00045); // keeps distant armor seams smooth & alias-free!

    // Base albedo from original Amiga track palette color (preserves planet theme!)
    vec3 albedo = pow(max(vColor, vec3(0.015)), vec3(1.32));
    vec3 emissive = vec3(0.0);
    float roughness = 0.42;
    float metallic  = 0.25;
    float heightField = 0.0;

    if (uHdTextures == 0) {
        // Standard Smooth Modern HD look (subtle panel seams + guide rails)
        float gridU = abs(fract(vUV.x * 4.0) - 0.5);
        float gridV = abs(fract(vUV.y * 2.0) - 0.5);
        float seam  = smoothstep(0.46, 0.495, max(gridU, gridV));
        albedo *= mix(1.0, 0.72, seam * 0.55);

        if (vFaceType > 1.5 && vFaceType < 2.5) {
            float edgeGlow = smoothstep(0.41, 0.495, abs(vUV.x - 0.5));
            float pulse = 0.85 + 0.15 * sin(vUV.y * 6.28318 - uTime * 8.0);
            emissive += vec3(0.18, 0.78, 1.35) * edgeGlow * 1.4 * pulse;
            float centerLine = 1.0 - smoothstep(0.015, 0.04, abs(vUV.x - 0.5));
            float dash = step(0.45, fract(vUV.y * 1.0));
            emissive += vec3(1.15, 0.88, 0.25) * centerLine * dash * 0.55;
        } else if (vFaceType > 5.5) {
            // DARKENED BLACKOUT TUNNEL (Champ3 Otyaka seg 75..89 & Pits entry): pitch-dark stealth vault!
            albedo = vec3(0.012, 0.014, 0.020);
            float dimSeam = smoothstep(0.47, 0.495, abs(fract(vUV.x * 2.0) - 0.5));
            emissive += vec3(0.05, 0.07, 0.12) * dimSeam;
        } else if (vFaceType > 4.5) {
            // FLASHING RED/BLACK PIT-ENTRY PORTAL (exact PD 0x11a6e / table 0x2016!)
            float flashOn = step(0.5, fract(uTime * 3.5));
            float chevron = step(0.45, fract(vUV.x * 5.0 - uTime * 2.5));
            albedo = mix(vec3(0.04, 0.01, 0.01), vec3(0.92, 0.06, 0.04), flashOn);
            emissive += vec3(1.65, 0.14, 0.08) * (0.25 + 1.15 * flashOn) * (0.65 + 0.35 * chevron);
        } else if (vFaceType > 3.5) {
            float checker = mod(floor(vUV.x * 8.0) + floor(vUV.y * 4.0), 2.0);
            albedo = mix(vec3(0.08), vec3(0.95), checker);
            emissive += vec3(1.2, 0.35, 0.15) * (1.0 - checker) * 0.35;
        } else if (vFaceType < 0.5) {
            float lightBar = (1.0 - smoothstep(0.08, 0.14, abs(vUV.x - 0.5))) * step(0.65, fract(vUV.y));
            emissive += vec3(1.3, 1.4, 1.6) * lightBar * 1.25;
        }
    } else {
        // =====================================================================
        // EXTRA HD PROCEDURAL GLSL MATERIALS & BUMP MAPPING (ZERO IMAGE ASSETS)
        // =====================================================================
        if (vFaceType > 1.5 && vFaceType < 2.5) {
            // TRACK FLOOR: Anti-Grav Composite Tiles + Magnetic Coils + Wet Storm Sheen
            vec2 tileUV = vec2(vUV.x * 6.0, vUV.y * 3.0);
            vec2 tileId = floor(tileUV);
            vec2 tileF  = fract(tileUV);

            // Micro-asphalt / carbon-composite grain + directional speed-brush streaks
            float grain = fbm(vec2(vUV.x * 28.0, vUV.y * 10.0));
            float brushed = valueNoise(vec2(vUV.x * 64.0, vUV.y * 6.0));
            float tileVar = (hash21(tileId) - 0.5) * 0.09;

            // Beveled deck seams
            float seamX = smoothstep(0.45, 0.495, abs(tileF.x - 0.5));
            float seamY = smoothstep(0.45, 0.495, abs(tileF.y - 0.5));
            float seam  = max(seamX, seamY);

            // Recessed central anti-grav induction track ribs
            float coilZone = 1.0 - smoothstep(0.10, 0.16, abs(vUV.x - 0.5));
            float coilRib  = 0.5 + 0.5 * sin(vUV.y * 37.699); // 6 ribs per segment

            albedo *= (0.86 + 0.22 * grain + 0.08 * brushed + tileVar);
            albedo *= mix(1.0, 0.52, seam * 0.85);
            albedo = mix(albedo, albedo * (0.78 + 0.25 * coilRib), coilZone * 0.65);

            heightField = (1.0 - seam) * 0.6 + grain * 0.28 + coilZone * coilRib * 0.22;
            roughness = mix(0.28, 0.55, grain) * (1.0 - uStormIntensity * 0.55); // Slick rain reflection in storms!
            metallic  = 0.42 + coilZone * 0.35;

            // Glowing magnetic containment edge rails
            float edgeGlow = smoothstep(0.42, 0.495, abs(vUV.x - 0.5));
            float edgeCore = smoothstep(0.465, 0.495, abs(vUV.x - 0.5));
            float pulse = 0.84 + 0.16 * sin(vUV.y * 6.28318 - uTime * 9.0);
            emissive += vec3(0.12, 0.72, 1.45) * edgeGlow * 1.25 * pulse;
            emissive += vec3(0.55, 0.95, 1.65) * edgeCore * 0.95;

            // Illuminated forward-pointing racing chevrons & center guide dash
            float cx = abs(vUV.x - 0.5);
            float chev = fract(vUV.y * 0.5 + cx * 2.2);
            float chevMask = (1.0 - smoothstep(0.05, 0.14, cx)) * smoothstep(0.02, 0.05, cx)
                           * smoothstep(0.0, 0.08, chev) * (1.0 - smoothstep(0.14, 0.22, chev));
            float centerDash = (1.0 - smoothstep(0.012, 0.032, cx)) * step(0.45, fract(vUV.y));
            emissive += vec3(1.20, 0.88, 0.22) * (centerDash * 0.65 + chevMask * 0.40);

            N = perturbNormal(N, vWorldPos, heightField, 14.0 * bumpFade);

        } else if ((vFaceType > 0.5 && vFaceType < 1.5) || (vFaceType > 2.5 && vFaceType < 3.5)) {
            // BANKED SIDE WALLS: Staggered Brushed-Titanium Armor Plates + Rivets + Structural Ribs + Neon Trim!
            // UV convention: vUV.x = 0 (top rim) -> 1 (bottom floor skirt), vUV.y = segment distance forward
            float row = floor(vUV.x * 4.0);
            float stagger = mod(row, 2.0) * 0.5;
            vec2 panelUV = vec2(vUV.x * 4.0, vUV.y * 2.0 + stagger);
            vec2 panelId = floor(panelUV);
            vec2 pf      = fract(panelUV);

            // Brushed metallic directional streaks + subtle micro-weathering noise
            float brush = valueNoise(vec2(vUV.x * 90.0, vUV.y * 8.0));
            float wear  = fbm(vec2(vUV.x * 14.0, vUV.y * 7.0));
            float panelTone = (hash21(panelId) - 0.5) * 0.14;

            // Deep beveled armor panel seams & inset borders
            float seamU = smoothstep(0.44, 0.492, abs(pf.x - 0.5));
            float seamV = smoothstep(0.44, 0.492, abs(pf.y - 0.5));
            float seam  = max(seamU, seamV);
            float bevel = smoothstep(0.38, 0.44, max(abs(pf.x - 0.5), abs(pf.y - 0.5))) * (1.0 - seam);

            // Corner rivets on each armor plate
            vec2 cornerD = abs(abs(pf - 0.5) - vec2(0.36, 0.36));
            float rivet = 1.0 - smoothstep(0.025, 0.055, length(cornerD));

            // Horizontal recessed structural corrugation ribs along mid-wall
            float ribBand = smoothstep(0.28, 0.34, vUV.x) * (1.0 - smoothstep(0.68, 0.74, vUV.x));
            float ribs    = 0.5 + 0.5 * sin(vUV.x * 75.398);

            // Subtle diagonal hazard/barrier micro-embossing on bright red/white curve barriers
            float diag = 0.5 + 0.5 * sin((vUV.x * 18.0 + vUV.y * 12.0) * 3.14159);
            float isBarrier = smoothstep(0.45, 0.85, max(vColor.r - vColor.b, 0.0));

            albedo *= (0.84 + 0.16 * brush + 0.16 * wear + panelTone);
            albedo *= mix(1.0, 0.42, seam * 0.90);
            albedo *= mix(1.0, 1.12, bevel * 0.45);
            albedo *= mix(1.0, 0.72, rivet * 0.65);
            albedo *= mix(1.0, 0.90 + 0.14 * ribs, ribBand * 0.55);
            albedo *= mix(1.0, 0.92 + 0.12 * diag, isBarrier * 0.45);

            // Top parapet dark trim & lower safety bumper skirt
            float topTrim = 1.0 - smoothstep(0.04, 0.08, vUV.x);
            float botTrim = smoothstep(0.90, 0.96, vUV.x);
            albedo = mix(albedo, albedo * 0.45, (topTrim + botTrim) * 0.75);

            // Sleek illuminated neon speed-rail strip near the top & bottom of every wall
            float topStrip = (1.0 - smoothstep(0.010, 0.026, abs(vUV.x - 0.10)))
                           * (0.55 + 0.45 * step(0.25, fract(vUV.y * 2.0)));
            float botStrip = (1.0 - smoothstep(0.012, 0.032, abs(vUV.x - 0.90)));
            float wave = 0.82 + 0.18 * sin(vUV.y * 4.0 - uTime * 7.5);
            vec3 railTint = mix(vec3(0.20, 0.88, 1.40), vec3(1.45, 0.45, 0.18), isBarrier);
            emissive += railTint * (topStrip * 0.85 + botStrip * 0.65) * wave;

            heightField = (1.0 - seam) * 0.65 + bevel * 0.20 - rivet * 0.25
                        + ribBand * ribs * 0.18 + brush * 0.12 + wear * 0.16;
            roughness = clamp(0.26 + wear * 0.34 - bevel * 0.10, 0.14, 0.75);
            metallic  = 0.52 + 0.25 * (1.0 - wear);

            N = perturbNormal(N, vWorldPos, heightField, 16.0 * bumpFade);

        } else if (vFaceType > 5.5) {
            // DARKENED BLACKOUT TUNNEL (Champ3 Otyaka seg 75..89 & Pits entry): ultra-dark stealth obsidian!
            float grain = fbm(vec2(vUV.x * 16.0, vUV.y * 8.0));
            albedo = vec3(0.010, 0.012, 0.018) * (0.75 + 0.4 * grain);
            float faintEdge = smoothstep(0.47, 0.498, abs(vUV.x - 0.5));
            emissive += vec3(0.06, 0.09, 0.16) * faintEdge;
            roughness = 0.65;
            metallic  = 0.35;
        } else if (vFaceType > 4.5) {
            // FLASHING RED/BLACK PIT-ENTRY PORTAL (exact PD 0x11a6e / table 0x2016!)
            float flashOn = step(0.5, fract(uTime * 3.5));
            float smoothPulse = 0.5 + 0.5 * sin(uTime * 22.0);
            float stripes = step(0.40, fract((vUV.x * 6.0 + vUV.y * 4.0) - uTime * 3.0));
            float border = smoothstep(0.42, 0.49, max(abs(vUV.x - 0.5), abs(fract(vUV.y) - 0.5)));
            albedo = mix(vec3(0.03, 0.01, 0.01), vec3(0.95, 0.05, 0.03), flashOn);
            emissive += vec3(1.85, 0.12, 0.06) * (0.30 + 1.35 * flashOn) * (0.60 + 0.40 * stripes);
            emissive += vec3(1.60, 0.85, 0.18) * border * (0.6 + 0.6 * smoothPulse);
            roughness = 0.22;
            metallic  = 0.70;
        } else if (vFaceType > 3.5) {
            // SPECIAL / TUNNEL PORTAL / START-FINISH GATE: Carbon-Fiber Checkered Gantry + Beacon Glow
            float checker = mod(floor(vUV.x * 8.0) + floor(vUV.y * 4.0), 2.0);
            float weave = 0.90 + 0.10 * sin(vUV.x * 160.0) * sin(vUV.y * 80.0);
            albedo = mix(vec3(0.06), vec3(0.94), checker) * weave;
            emissive += vec3(1.35, 0.38, 0.12) * (1.0 - checker) * 0.48;
            roughness = 0.25;
            metallic  = 0.60;
        } else {
            // TUNNEL CEILING: Corrugated Industrial Vault Beams + Overhead Plasma Light Strips
            float beam = smoothstep(0.38, 0.48, abs(fract(vUV.y * 2.0) - 0.5));
            float grain = fbm(vec2(vUV.x * 16.0, vUV.y * 8.0));
            albedo *= (0.72 + 0.22 * grain) * mix(1.0, 0.48, beam);
            float lightBar = (1.0 - smoothstep(0.06, 0.13, abs(vUV.x - 0.5)))
                           * step(0.58, fract(vUV.y)) * (1.0 - beam);
            emissive += vec3(1.25, 1.42, 1.75) * lightBar * 1.45;
            heightField = (1.0 - beam) * 0.7 + grain * 0.2;
            roughness = 0.48;
            metallic  = 0.55;
            N = perturbNormal(N, vWorldPos, heightField, 14.0 * bumpFade);
        }
    }

    vec3 H = normalize(L + V);
    float ndotl = max(dot(N, L), 0.0);
    float hemi  = 0.5 + 0.5 * N.y;
    vec3 ambient = mix(uFogColor * 0.36, uSkyTop * 0.65 + vec3(0.14), hemi);

    float specPower = mix(92.0, 14.0, clamp(roughness, 0.0, 1.0));
    float spec = pow(max(dot(N, H), 0.0), specPower);
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 4.0);

    vec3 specTint = mix(uSunColor, albedo * uSunColor * 1.35, metallic * 0.55);
    vec3 lit = albedo * (ambient + uSunColor * (ndotl * 1.22 + uLightningFlash * 1.4))
             + specTint * spec * (0.35 + 0.55 * (1.0 - roughness))
             + uSkyHorizon * fresnel * (0.24 + 0.28 * metallic)
             + emissive;

    // Exponential squared atmospheric distance fog
    float fogFactor = 1.0 - exp(-pow(dist * uFogDensity * (1.0 + uStormIntensity * 0.9), 2.0));
    vec3 stormFog = mix(uFogColor, vec3(0.85, 0.92, 1.0), uLightningFlash * 0.55);
    vec3 finalCol = mix(lit, stormFog, clamp(fogFactor, 0.0, 0.96));

    FragColor = vec4(finalCol, 1.0);
}
