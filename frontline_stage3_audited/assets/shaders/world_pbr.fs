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
uniform float roughnessBase;  // 0.1..1.0

out vec4 finalColor;

void main() {
    vec4 texCol = texture(texture0, fragTexCoord);
    vec3 albedo = texCol.rgb * colDiffuse.rgb * fragColor.rgb;
    // Rain wetness darkens porous concrete/asphalt/soil
    albedo *= mix(1.0, 0.64, clamp(wetness, 0.0, 1.0));

    vec3 N = normalize(fragNormal);
    vec3 L = normalize(sunDir);
    vec3 V = normalize(viewPos - fragPos);
    vec3 H = normalize(L + V);

    float ndl = max(dot(N, L), 0.0);
    float rough = clamp(mix(roughnessBase, 0.18, wetness), 0.08, 1.0);
    float shininess = mix(96.0, 6.0, rough * rough);
    float spec = pow(max(dot(N, H), 0.0), shininess) * mix(0.18, 0.55, wetness) * ndl;

    // Hemisphere ambient fill (sky above, bounced ground below)
    float hemi = N.y * 0.5 + 0.5;
    vec3 ambient = ambientColor * mix(0.45, 1.0, hemi);
    vec3 lit = albedo * (ambient + sunColor * ndl) + sunColor * spec;

    // Exponential distance fog matching EnvironmentSystem
    float dist = length(viewPos - fragPos);
    float fogFactor = clamp(1.0 - exp(-dist * fogDensity), 0.0, 0.90);
    vec3 outRgb = mix(lit, fogColor, fogFactor);

    finalColor = vec4(outRgb, texCol.a * colDiffuse.a * fragColor.a);
}
