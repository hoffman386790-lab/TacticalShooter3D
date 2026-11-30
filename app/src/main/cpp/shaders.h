#pragma once

inline const char* VERTEX_SHADER_SRC = R"(#version 300 es
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;

uniform mat4 uMVP;
uniform mat4 uModel;

out vec3 vNormal;
out vec3 vWorldPos;
out vec2 vUV;

void main() {
    vec4 worldPos = uModel * vec4(aPos, 1.0);
    vWorldPos = worldPos.xyz;
    vNormal = mat3(uModel) * aNormal;
    vUV = aUV;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

inline const char* FRAGMENT_SHADER_SRC = R"(#version 300 es
precision highp float;

in vec3 vNormal;
in vec3 vWorldPos;
in vec2 vUV;

uniform vec3 uBaseColor;
uniform vec3 uLightDir;
uniform float uTime;
uniform int uMaterialType; // 0 = Escenario/Cobertura, 1 = Personaje, 2 = Arma Skin Animada, 3 = HUD/Mira

out vec4 FragColor;

void main() {
    if (uMaterialType == 3) {
        FragColor = vec4(uBaseColor, 0.85);
        return;
    }

    vec3 N = normalize(vNormal);
    vec3 L = normalize(uLightDir);
    float diff = max(dot(N, L), 0.18);
    vec3 color = uBaseColor * diff;

    // Skin animada tipo Plasma / Lava Liquida para el rifle
    if (uMaterialType == 2) {
        float wave1 = sin(vUV.x * 14.0 + uTime * 4.5 + sin(vUV.y * 10.0 - uTime * 3.0));
        float wave2 = cos(vUV.y * 16.0 - uTime * 5.0 + vUV.x * 8.0);
        float energy = smoothstep(0.15, 0.95, (wave1 + wave2) * 0.5 + 0.5);
        vec3 darkMetal = vec3(0.08, 0.09, 0.12) * diff;
        vec3 plasmaGlow = mix(vec3(0.0, 0.55, 1.0), vec3(0.4, 0.95, 1.0), energy);
        color = mix(darkMetal, plasmaGlow * 1.4, energy);
    }

    FragColor = vec4(color, 1.0);
}
)";
