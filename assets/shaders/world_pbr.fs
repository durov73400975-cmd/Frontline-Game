#version 330

in vec3 fragPos;
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec4 fragColor;

uniform sampler2D texture0;      // base model texture (white 1x1 when untextured)
uniform sampler2D uAlbedoMap;    // PBR world albedo map
uniform sampler2D uNormalMap;    // PBR tangent-space normal map
uniform sampler2D uRoughnessMap; // PBR roughness map (grayscale)
uniform float uUsePbrMaps;       // 0.0 = fallback procedural, 1.0 = full PBR maps
uniform float uPbrUvScale;       // world-space tiling scale (meters^-1)
uniform float uPbrBlend;         // albedo detail blend weight (preserves authored tints)

uniform vec4 colDiffuse;
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform vec3 ambientColor;
uniform vec3 viewPos;
uniform vec3 fogColor;
uniform float fogDensity;
uniform float wetness;           // 0..1 from EnvironmentSystem
uniform float roughnessBase;     // per-model calibrated roughness (0.1..1.0)

out vec4 finalColor;

float Hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main() {
    vec4 texCol = texture(texture0, fragTexCoord);
    vec3 albedo = texCol.rgb * colDiffuse.rgb * fragColor.rgb;
    float wet = clamp(wetness, 0.0, 1.0);

    vec3 N = normalize(fragNormal);
    float dist = length(viewPos - fragPos);
    float detailFade = clamp(1.0 - dist / 180.0, 0.0, 1.0);

    float rough = roughnessBase;

    // Box-projected world-space PBR sampling so untextured GLBs & buildings get crisp micro-relief
    if (uUsePbrMaps > 0.5 && detailFade > 0.01) {
        vec3 an = abs(N);
        float uvScale = (uPbrUvScale > 0.001) ? uPbrUvScale : 0.22;
        vec2 pbrUv = (an.y > an.x && an.y > an.z) ? fragPos.xz :
                     (an.x > an.z ? fragPos.zy : fragPos.xy);
        pbrUv *= uvScale;

        vec3 pbrAlb = texture(uAlbedoMap, pbrUv).rgb;
        float albWeight = clamp(uPbrBlend, 0.0, 1.0) * detailFade;
        // Multiply-overlay keeps authored brick/plaster/vehicle colors while adding real surface grain
        vec3 modulated = albedo * mix(vec3(1.0), pbrAlb * 1.32, albWeight);
        albedo = mix(albedo, modulated, 0.85);

        vec3 tNorm = texture(uNormalMap, pbrUv).xyz * 2.0 - 1.0;
        vec3 upRef = (an.y > 0.9) ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 1.0, 0.0);
        vec3 T = normalize(cross(upRef, N));
        vec3 B = cross(N, T);
        vec3 mappedN = normalize(T * tNorm.x + B * tNorm.y + N * tNorm.z);
        N = normalize(mix(N, mappedN, 0.48 * detailFade));

        float mapRough = texture(uRoughnessMap, pbrUv).r;
        rough = mix(roughnessBase, mix(roughnessBase, mapRough, 0.65), detailFade);
    }

    // Subtle macro tonal variation across world coordinates so adjacent buildings never look stamped
    float macroVar = 0.94 + 0.12 * Hash21(floor(fragPos.xz * 0.08));
    float micro = (Hash21(floor(fragPos.xz * 3.5 + fragPos.y * 2.5)) - 0.5) * 0.045 * detailFade;
    albedo *= mix(1.0, macroVar, 0.42);
    albedo = clamp(albedo + vec3(micro), 0.0, 1.0);

    // Rain wetness darkens porous concrete/asphalt/soil
    albedo *= mix(1.0, 0.62, wet);

    vec3 L = normalize(sunDir);
    vec3 V = normalize(viewPos - fragPos);
    vec3 H = normalize(L + V);

    float ndl = max(dot(N, L), 0.0);
    float wrap = clamp((dot(N, L) + 0.14) / 1.14, 0.0, 1.0);
    float diff = mix(ndl, wrap, 0.25);

    rough = clamp(mix(rough + micro * 1.1, 0.15, wet), 0.08, 1.0);
    float shininess = mix(116.0, 6.0, rough * rough);
    float specStrength = mix(0.24, 0.66, wet) * mix(1.15, 0.25, rough);
    float spec = pow(max(dot(N, H), 0.0), shininess) * specStrength * ndl;

    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 4.0);
    vec3 rim = ambientColor * fresnel * mix(0.10, 0.34, wet);

    float hemi = N.y * 0.5 + 0.5;
    vec3 groundBounce = ambientColor * vec3(0.45, 0.41, 0.35);
    vec3 ambient = mix(groundBounce, ambientColor * 1.06, hemi);
    vec3 lit = albedo * (ambient + sunColor * diff * 1.08) + sunColor * spec + rim;

    lit = lit / (lit + vec3(1.25)) * 1.92;

    float fogFactor = clamp(1.0 - exp(-dist * fogDensity), 0.0, 0.90);
    vec3 outRgb = mix(lit, fogColor, fogFactor);

    finalColor = vec4(outRgb, texCol.a * colDiffuse.a * fragColor.a);
}
