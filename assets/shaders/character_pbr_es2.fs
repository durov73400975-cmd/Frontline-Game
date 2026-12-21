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
    vec3 L = normalize(-sunDir);
    vec3 V = normalize(viewPos - fragPosition);
    vec3 H = normalize(L + V);

    float ndl = max(dot(N, L), 0.0);
    float diff = mix(ndl, clamp((dot(N, L) + 0.25) / 1.25, 0.0, 1.0), 0.55);

    float shininess = mix(64.0, 6.0, clamp(uRoughness, 0.08, 1.0));
    float spec = pow(max(dot(N, H), 0.0), shininess) * mix(0.05, 0.58, clamp(uMetallic + (1.0 - uRoughness) * 0.35, 0.0, 1.0));

    vec3 lit = baseCol * (ambientColor + sunColor * diff) + mix(vec3(0.04), baseCol, uMetallic) * spec * sunColor;
    lit = mix(lit, vec3(1.0, 0.88, 0.35), clamp(uHitFlash, 0.0, 1.0));

    float dist = length(viewPos - fragPosition);
    float fogFactor = 1.0 - exp(-dist * fogDensity * 0.0045);
    lit = mix(lit, fogColor, clamp(fogFactor, 0.0, 0.82));

    gl_FragColor = vec4(lit, alpha);
}
