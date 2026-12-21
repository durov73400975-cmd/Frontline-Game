#version 330

in vec3 fragPosition;
in vec2 fragTexCoord;
in vec4 fragColor;
in vec3 fragNormal;

uniform sampler2D texture0;
uniform vec4 colDiffuse;

// Material & lighting uniforms
uniform vec3 viewPos;
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform vec3 ambientColor;
uniform vec3 fogColor;
uniform float fogDensity;
uniform float uRoughness;     // 0.05 = glass/glossy, 0.85 = matte cloth/nylon
uniform float uMetallic;      // 0.0 = fabric/skin, 0.85 = painted/bare metal
uniform float uHitFlash;      // 0..1 impact flash

out vec4 finalColor;

void main() {
    vec4 texel = texture(texture0, fragTexCoord);
    vec3 baseCol = texel.rgb * colDiffuse.rgb * fragColor.rgb;
    float alpha = texel.a * colDiffuse.a * fragColor.a;

    vec3 N = normalize(fragNormal);
    vec3 L = normalize(-sunDir);
    vec3 V = normalize(viewPos - fragPosition);
    vec3 H = normalize(L + V);

    // Half-Lambert diffuse wrap gives softer, natural cloth & skin shading
    float ndl = max(dot(N, L), 0.0);
    float wrapDiff = clamp((dot(N, L) + 0.25) / 1.25, 0.0, 1.0);
    float diff = mix(ndl, wrapDiff, clamp(uRoughness, 0.2, 0.9));

    // Specular highlight (Blinn-Phong shaped by roughness)
    float shininess = mix(96.0, 6.0, clamp(uRoughness, 0.05, 1.0));
    float specPow = pow(max(dot(N, H), 0.0), shininess);
    float specStrength = mix(0.06, 0.72, clamp(uMetallic + (1.0 - uRoughness) * 0.45, 0.0, 1.0));
    vec3 F0 = mix(vec3(0.04), baseCol, clamp(uMetallic, 0.0, 1.0));
    vec3 spec = F0 * specPow * specStrength * sunColor;

    // Subtle Fresnel rim for realistic fabric edge grazing & helmet silhouette readability
    float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    vec3 rimLight = ambientColor * rim * mix(0.18, 0.42, 1.0 - uRoughness);

    vec3 lit = baseCol * (ambientColor + sunColor * diff) + spec + rimLight;

    // Hit feedback flash
    lit = mix(lit, vec3(1.0, 0.88, 0.35), clamp(uHitFlash, 0.0, 1.0));

    // Exponential distance fog
    float dist = length(viewPos - fragPosition);
    float fogFactor = 1.0 - exp(-dist * fogDensity * 0.0045);
    lit = mix(lit, fogColor, clamp(fogFactor, 0.0, 0.82));

    finalColor = vec4(lit, alpha);
}
