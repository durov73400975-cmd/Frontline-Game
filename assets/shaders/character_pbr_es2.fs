#version 100
precision mediump float;

varying vec3 fragPosition;
varying vec2 fragTexCoord;
varying vec4 fragColor;
varying vec3 fragNormal;

uniform sampler2D texture0;
uniform vec4 colDiffuse;

uniform vec3 viewPos;
uniform vec3 sunDir;
uniform vec3 sunColor;
uniform vec3 ambientColor;
uniform vec3 fogColor;
uniform float fogDensity;
uniform float uRoughness;
uniform float uMetallic;
uniform float uHitFlash;

void main() {
    vec4 texel = texture2D(texture0, fragTexCoord);
    vec3 baseCol = texel.rgb * colDiffuse.rgb * fragColor.rgb;
    float alpha = texel.a * colDiffuse.a * fragColor.a;

    vec3 N = normalize(fragNormal);
    vec3 L = normalize(sunDir);
    vec3 V = normalize(viewPos - fragPosition);
    vec3 H = normalize(L + V);

    float ndl = max(dot(N, L), 0.0);
    float diff = mix(ndl, clamp((dot(N, L) + 0.25) / 1.25, 0.0, 1.0), 0.55);

    float hemi = N.y * 0.5 + 0.5;
    vec3 ambient = mix(ambientColor * vec3(0.44, 0.40, 0.34), ambientColor * 1.06, hemi);

    float rough = clamp(uRoughness, 0.05, 1.0);
    float shininess = mix(48.0, 6.0, rough * rough);
    float specPow = pow(max(dot(N, H), 0.0), shininess) * ndl;
    vec3 spec = mix(vec3(0.04), baseCol, clamp(uMetallic, 0.0, 1.0)) * specPow * 0.45 * sunColor;

    float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    vec3 rimLight = ambientColor * rim * 0.20;

    vec3 lit = baseCol * (ambient + sunColor * diff) + spec + rimLight;
    lit = lit / (lit + vec3(1.15)) * 1.85;
    lit = mix(lit, vec3(1.0, 0.88, 0.35), clamp(uHitFlash, 0.0, 1.0));

    float dist = length(viewPos - fragPosition);
    float fogFactor = 1.0 - exp(-dist * fogDensity);
    lit = mix(lit, fogColor, clamp(fogFactor, 0.0, 0.90));

    gl_FragColor = vec4(lit, alpha);
}
