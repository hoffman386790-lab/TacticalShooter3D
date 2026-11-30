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
uniform vec3 uCamPos;
uniform float uTime;
uniform float uMuzzleGlow;
uniform int uMaterialType; // 0=Concreto/Arena, 1=Armadura, 2=Skin Liquida Arma, 3=HUD Cristal, 4=Fuego/Chispas

out vec4 FragColor;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}

float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), u.x),
               mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), u.x), u.y);
}

void main() {
    if (uMaterialType == 3) {
        float edge = max(abs(vUV.x - 0.5), abs(vUV.y - 0.5)) * 2.0;
        float border = smoothstep(0.80, 0.98, edge);
        vec3 hudCol = mix(uBaseColor * 0.65, uBaseColor * 1.45, border);
        FragColor = vec4(hudCol, mix(0.32, 0.88, border));
        return;
    }

    if (uMaterialType == 4) {
        FragColor = vec4(uBaseColor * 1.9, 0.96);
        return;
    }

    vec3 N = normalize(vNormal);
    vec3 L = normalize(uLightDir);
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 H = normalize(L + V);

    // Textura procedural de concreto y metal industrial
    float grain = noise(vWorldPos.xz * 3.8 + vWorldPos.yy * 4.2) * 0.35 +
                  noise(vWorldPos.xz * 15.0) * 0.15;
    vec3 albedo = uBaseColor * (0.76 + grain);

    // Iluminacion Cel-Shading + Rim Light de alta calidad
    float NdotL = dot(N, L);
    float cel = smoothstep(-0.15, 0.05, NdotL) * 0.55 + smoothstep(0.45, 0.58, NdotL) * 0.30 + 0.22;
    float spec = smoothstep(0.75, 0.86, max(dot(N, H), 0.0)) * 0.48;
    float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    vec3 rimCol = vec3(0.32, 0.74, 1.0) * rim * 0.58;
    vec3 muzzleLight = vec3(1.0, 0.65, 0.2) * uMuzzleGlow * 0.50;

    vec3 color = albedo * cel + vec3(spec) + rimCol + muzzleLight;

    // Placas luminosas en armaduras
    if (uMaterialType == 1) {
        float core = smoothstep(0.35, 0.42, 1.0 - length(vUV - vec2(0.5, 0.55)));
        color += vec3(0.1, 0.65, 1.0) * core * 0.90;
    }

    // Skin animada liquida en el rifle
    if (uMaterialType == 2) {
        float w1 = sin(vUV.x * 18.0 + uTime * 4.8 + sin(vUV.y * 12.0 - uTime * 3.5));
        float w2 = cos(vUV.y * 20.0 - uTime * 5.2 + vUV.x * 10.0);
        float energy = smoothstep(0.10, 0.90, (w1 + w2) * 0.5 + 0.5);
        vec3 darkAlloy = vec3(0.06, 0.08, 0.11) * cel + vec3(spec * 1.5);
        vec3 liquidGlow = mix(vec3(0.05, 0.55, 1.0), vec3(0.65, 0.98, 1.0), energy);
        color = mix(darkAlloy, liquidGlow * 1.65, energy) + rimCol + muzzleLight;
    }

    color = pow(max(color, vec3(0.0)), vec3(0.92));
    FragColor = vec4(color, 1.0);
}
)";
