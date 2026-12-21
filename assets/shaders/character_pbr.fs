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
    // EnvironmentSystem::GetSunDirection() points TOWARD the sun (+Y)
    vec3 L = normalize(sunDir);
    vec3 V = normalize(viewPos - fragPosition);
    vec3 H = normalize(L + V);

    // Half-Lambert diffuse wrap gives softer, natural cloth & skin shading
    float ndl = max(dot(N, L), 0.0);
    float wrapDiff = clamp((dot(N, L) + 0.25) / 1.25, 0.0, 1.0);
    float diff = mix(ndl, wrapDiff, clamp(uRoughness, 0.2, 0.9));

    // Hemisphere ambient fill (sky above, bounced earth below)
    float hemi = N.y * 0.5 + 0.5;
    vec3 groundBounce = ambientColor * vec3(0.44, 0.40, 0.34);
    vec3 ambient = mix(groundBounce, ambientColor * 1.06, hemi);

    // Specular highlight (Blinn-Phong shaped by roughness + energy tint)
    float rough = clamp(uRoughness, 0.05, 1.0);
    float shininess = mix(112.0, 6.0, rough * rough);
    float specPow = pow(max(dot(N, H), 0.0), shininess) * ndl;
    float specStrength = mix(0.08, 0.78, clamp(uMetallic + (1.0 - rough) * 0.45, 0.0, 1.0));
    vec3 F0 = mix(vec3(0.04), baseCol, clamp(uMetallic, 0.0, 1.0));
    vec3 spec = F0 * specPow * specStrength * sunColor;

    // Subtle Fresnel rim for realistic fabric edge grazing & helmet silhouette readability
    float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    vec3 rimLight = ambientColor * rim * mix(0.16, 0.40, 1.0 - rough);

    vec3 lit = baseCol * (ambient + sunColor * diff) + spec + rimLight;

    // Soft highlight roll-off to avoid harsh white clipping in bright sun
    lit = lit / (lit + vec3(1.15)) * 1.85;

    // Hit feedback flash
    lit = mix(lit, vec3(1.0, 0.88, 0.35), clamp(uHitFlash, 0.0, 1.0));

    // Exponential distance fog aligned with world_pbr.fs
    float dist = length(viewPos - fragPosition);
    float fogFactor = 1.0 - exp(-dist * fogDensity);
    lit = mix(lit, fogColor, clamp(fogFactor, 0.0, 0.90));

    finalColor = vec4(lit, alpha);
}
