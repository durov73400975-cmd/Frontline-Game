#version 330

in vec3 fragPos;
in vec2 fragTexCoord;
in vec3 fragNormal;
in vec4 fragColor;

uniform sampler2D texture0;   // albedo
uniform vec4 colDiffuse;
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform vec3 ambientColor;
uniform vec3 viewPos;
uniform vec3 fogColor;
uniform float fogDensity;
uniform float wetness;        // 0..1 from EnvironmentSystem (darkens albedo + boosts spec)
uniform float roughnessBase;  // per-model calibrated roughness (0.1..1.0)

out vec4 finalColor;

// Lightweight world-space micro-grain to break up repetition on large facades & terrain
float Hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main() {
    vec4 texCol = texture(texture0, fragTexCoord);
    vec3 albedo = texCol.rgb * colDiffuse.rgb * fragColor.rgb;
    float wet = clamp(wetness, 0.0, 1.0);

    float dist = length(viewPos - fragPos);
    // Subtle macro tonal variation across world coordinates so adjacent buildings never look stamped
    float macroVar = 0.94 + 0.12 * Hash21(floor(fragPos.xz * 0.08));
    // Subtle close-range surface micro-grain (fades out cleanly with distance for zero shimmer)
    float detailFade = clamp(1.0 - dist / 140.0, 0.0, 1.0);
    float micro = (Hash21(floor(fragPos.xz * 3.5 + fragPos.y * 2.5)) - 0.5) * 0.055 * detailFade;
    albedo *= mix(1.0, macroVar, 0.45);
    albedo = clamp(albedo + vec3(micro), 0.0, 1.0);

    // Rain wetness darkens porous concrete/asphalt/soil
    albedo *= mix(1.0, 0.62, wet);

    vec3 N = normalize(fragNormal);
    vec3 L = normalize(sunDir);
    vec3 V = normalize(viewPos - fragPos);
    vec3 H = normalize(L + V);

    float ndl = max(dot(N, L), 0.0);
    // Subtle wrap diffuse keeps shaded facades legible without flattening shadows
    float wrap = clamp((dot(N, L) + 0.14) / 1.14, 0.0, 1.0);
    float diff = mix(ndl, wrap, 0.25);

    float rough = clamp(mix(roughnessBase + micro * 1.4, 0.15, wet), 0.08, 1.0);
    float shininess = mix(116.0, 6.0, rough * rough);
    float specStrength = mix(0.24, 0.66, wet) * mix(1.15, 0.25, rough);
    float spec = pow(max(dot(N, H), 0.0), shininess) * specStrength * ndl;

    // Grazing Fresnel rim for atmospheric depth on rooftops and vehicle silhouettes
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 4.0);
    vec3 rim = ambientColor * fresnel * mix(0.10, 0.34, wet);

    // Hemisphere ambient fill (sky above, bounced ground below)
    float hemi = N.y * 0.5 + 0.5;
    vec3 groundBounce = ambientColor * vec3(0.45, 0.41, 0.35);
    vec3 ambient = mix(groundBounce, ambientColor * 1.06, hemi);
    vec3 lit = albedo * (ambient + sunColor * diff * 1.08) + sunColor * spec + rim;

    // Soft highlight roll-off prevents sunlit concrete/plaster from clipping flat white
    lit = lit / (lit + vec3(1.25)) * 1.92;

    // Exponential distance fog matching EnvironmentSystem
    float fogFactor = clamp(1.0 - exp(-dist * fogDensity), 0.0, 0.90);
    vec3 outRgb = mix(lit, fogColor, fogFactor);

    finalColor = vec4(outRgb, texCol.a * colDiffuse.a * fragColor.a);
}
