#version 100
precision mediump float;

varying vec3 fragPos;
varying vec2 fragTexCoord;
varying vec3 fragNormal;
varying vec4 fragColor;

uniform sampler2D texture0;
uniform sampler2D uAlbedoMap;
uniform sampler2D uNormalMap;
uniform sampler2D uRoughnessMap;
uniform float uUsePbrMaps;
uniform float uPbrUvScale;
uniform float uPbrBlend;

uniform vec4 colDiffuse;
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform vec3 ambientColor;
uniform vec3 viewPos;
uniform vec3 fogColor;
uniform float fogDensity;
uniform float wetness;
uniform float roughnessBase;

float Hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main() {
    vec4 texCol = texture2D(texture0, fragTexCoord);
    vec3 albedo = texCol.rgb * colDiffuse.rgb * fragColor.rgb;
    float wet = clamp(wetness, 0.0, 1.0);

    vec3 N = normalize(fragNormal);
    float dist = length(viewPos - fragPos);
    float detailFade = clamp(1.0 - dist / 140.0, 0.0, 1.0);
    float rough = roughnessBase;

    if (uUsePbrMaps > 0.5 && detailFade > 0.02) {
        vec3 an = abs(N);
        float uvScale = (uPbrUvScale > 0.001) ? uPbrUvScale : 0.22;
        vec2 pbrUv = (an.y > an.x && an.y > an.z) ? fragPos.xz :
                     (an.x > an.z ? fragPos.zy : fragPos.xy);
        pbrUv *= uvScale;

        vec3 pbrAlb = texture2D(uAlbedoMap, pbrUv).rgb;
        float albWeight = clamp(uPbrBlend, 0.0, 1.0) * detailFade;
        albedo *= mix(vec3(1.0), pbrAlb * 1.30, albWeight * 0.85);

        vec3 tNorm = texture2D(uNormalMap, pbrUv).xyz * 2.0 - 1.0;
        vec3 upRef = (an.y > 0.9) ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 1.0, 0.0);
        vec3 T = normalize(cross(upRef, N));
        vec3 B = cross(N, T);
        vec3 mappedN = normalize(T * tNorm.x + B * tNorm.y + N * tNorm.z);
        N = normalize(mix(N, mappedN, 0.42 * detailFade));

        float mapRough = texture2D(uRoughnessMap, pbrUv).r;
        rough = mix(roughnessBase, mix(roughnessBase, mapRough, 0.60), detailFade);
    }

    float macroVar = 0.94 + 0.12 * Hash21(floor(fragPos.xz * 0.08));
    albedo *= mix(1.0, macroVar, 0.42);
    albedo *= mix(1.0, 0.62, wet);

    vec3 L = normalize(sunDir);
    vec3 V = normalize(viewPos - fragPos);
    vec3 H = normalize(L + V);

    float ndl = max(dot(N, L), 0.0);
    float wrap = clamp((dot(N, L) + 0.14) / 1.14, 0.0, 1.0);
    float diff = mix(ndl, wrap, 0.25);

    rough = clamp(mix(rough, 0.16, wet), 0.08, 1.0);
    float shininess = mix(48.0, 6.0, rough * rough);
    float specStrength = mix(0.20, 0.52, wet) * mix(1.10, 0.25, rough);
    float spec = pow(max(dot(N, H), 0.0), shininess) * specStrength * ndl;

    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 4.0);
    vec3 rim = ambientColor * fresnel * mix(0.08, 0.28, wet);

    float hemi = N.y * 0.5 + 0.5;
    vec3 groundBounce = ambientColor * vec3(0.45, 0.41, 0.35);
    vec3 ambient = mix(groundBounce, ambientColor * 1.06, hemi);
    vec3 lit = albedo * (ambient + sunColor * diff * 1.08) + sunColor * spec + rim;
    lit = lit / (lit + vec3(1.25)) * 1.92;

    float fogFactor = clamp(1.0 - exp(-dist * fogDensity), 0.0, 0.90);
    vec3 outRgb = mix(lit, fogColor, fogFactor);

    gl_FragColor = vec4(outRgb, texCol.a * colDiffuse.a * fragColor.a);
}
