#include "renderer.h"
#include "glb_loader.h"

#include <algorithm>
#include <android/log.h>
#include <cmath>
#include <cstddef>

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "GateRunner3D", __VA_ARGS__)

namespace {

constexpr float PI = 3.14159265359f;

void pushTri(std::vector<float>& out,
             Vec3 p0, Vec3 n0,
             Vec3 p1, Vec3 n1,
             Vec3 p2, Vec3 n2) {
    float v[18] = {
        p0.x, p0.y, p0.z, n0.x, n0.y, n0.z,
        p1.x, p1.y, p1.z, n1.x, n1.y, n1.z,
        p2.x, p2.y, p2.z, n2.x, n2.y, n2.z
    };
    out.insert(out.end(), v, v + 18);
}

std::vector<float> buildBoxMesh() {
    static const float CUBE[216] = {
        // Front (+Z)
        -0.5f,-0.5f, 0.5f,  0, 0, 1,   0.5f,-0.5f, 0.5f,  0, 0, 1,   0.5f, 0.5f, 0.5f,  0, 0, 1,
        -0.5f,-0.5f, 0.5f,  0, 0, 1,   0.5f, 0.5f, 0.5f,  0, 0, 1,  -0.5f, 0.5f, 0.5f,  0, 0, 1,
        // Back (-Z)
         0.5f,-0.5f,-0.5f,  0, 0,-1,  -0.5f,-0.5f,-0.5f,  0, 0,-1,  -0.5f, 0.5f,-0.5f,  0, 0,-1,
         0.5f,-0.5f,-0.5f,  0, 0,-1,  -0.5f, 0.5f,-0.5f,  0, 0,-1,   0.5f, 0.5f,-0.5f,  0, 0,-1,
        // Left (-X)
        -0.5f,-0.5f,-0.5f, -1, 0, 0,  -0.5f,-0.5f, 0.5f, -1, 0, 0,  -0.5f, 0.5f, 0.5f, -1, 0, 0,
        -0.5f,-0.5f,-0.5f, -1, 0, 0,  -0.5f, 0.5f, 0.5f, -1, 0, 0,  -0.5f, 0.5f,-0.5f, -1, 0, 0,
        // Right (+X)
         0.5f,-0.5f, 0.5f,  1, 0, 0,   0.5f,-0.5f,-0.5f,  1, 0, 0,   0.5f, 0.5f,-0.5f,  1, 0, 0,
         0.5f,-0.5f, 0.5f,  1, 0, 0,   0.5f, 0.5f,-0.5f,  1, 0, 0,   0.5f, 0.5f, 0.5f,  1, 0, 0,
        // Top (+Y)
        -0.5f, 0.5f, 0.5f,  0, 1, 0,   0.5f, 0.5f, 0.5f,  0, 1, 0,   0.5f, 0.5f,-0.5f,  0, 1, 0,
        -0.5f, 0.5f, 0.5f,  0, 1, 0,   0.5f, 0.5f,-0.5f,  0, 1, 0,  -0.5f, 0.5f,-0.5f,  0, 1, 0,
        // Bottom (-Y)
        -0.5f,-0.5f,-0.5f,  0,-1, 0,   0.5f,-0.5f,-0.5f,  0,-1, 0,   0.5f,-0.5f, 0.5f,  0,-1, 0,
        -0.5f,-0.5f,-0.5f,  0,-1, 0,   0.5f,-0.5f, 0.5f,  0,-1, 0,  -0.5f,-0.5f, 0.5f,  0,-1, 0,
    };
    return std::vector<float>(CUBE, CUBE + 216);
}

std::vector<float> buildSphereMesh(int stacks = 10, int slices = 14) {
    std::vector<float> out;
    for (int i = 0; i < stacks; ++i) {
        float v0 = static_cast<float>(i) / stacks;
        float v1 = static_cast<float>(i + 1) / stacks;
        float phi0 = v0 * PI;
        float phi1 = v1 * PI;

        for (int j = 0; j < slices; ++j) {
            float u0 = static_cast<float>(j) / slices;
            float u1 = static_cast<float>(j + 1) / slices;
            float th0 = u0 * 2.0f * PI;
            float th1 = u1 * 2.0f * PI;

            auto pt = [](float phi, float th) -> Vec3 {
                return {std::sin(phi) * std::cos(th) * 0.5f,
                        std::cos(phi) * 0.5f,
                        std::sin(phi) * std::sin(th) * 0.5f};
            };

            Vec3 p00 = pt(phi0, th0), p10 = pt(phi1, th0);
            Vec3 p11 = pt(phi1, th1), p01 = pt(phi0, th1);
            Vec3 n00 = normalize(p00), n10 = normalize(p10);
            Vec3 n11 = normalize(p11), n01 = normalize(p01);

            pushTri(out, p00, n00, p10, n10, p11, n11);
            pushTri(out, p00, n00, p11, n11, p01, n01);
        }
    }
    return out;
}

std::vector<float> buildCylinderMesh(int slices = 16) {
    std::vector<float> out;
    for (int i = 0; i < slices; ++i) {
        float a0 = (static_cast<float>(i) / slices) * 2.0f * PI;
        float a1 = (static_cast<float>(i + 1) / slices) * 2.0f * PI;
        float c0 = std::cos(a0), s0 = std::sin(a0);
        float c1 = std::cos(a1), s1 = std::sin(a1);

        Vec3 b0 = {c0 * 0.5f, -0.5f, s0 * 0.5f};
        Vec3 b1 = {c1 * 0.5f, -0.5f, s1 * 0.5f};
        Vec3 t0 = {c0 * 0.5f,  0.5f, s0 * 0.5f};
        Vec3 t1 = {c1 * 0.5f,  0.5f, s1 * 0.5f};
        Vec3 n0 = {c0, 0.0f, s0};
        Vec3 n1 = {c1, 0.0f, s1};

        // Side quad
        pushTri(out, b0, n0, b1, n1, t1, n1);
        pushTri(out, b0, n0, t1, n1, t0, n0);

        // Top cap
        pushTri(out, {0, 0.5f, 0}, {0, 1, 0}, t0, {0, 1, 0}, t1, {0, 1, 0});
        // Bottom cap
        pushTri(out, {0, -0.5f, 0}, {0, -1, 0}, b1, {0, -1, 0}, b0, {0, -1, 0});
    }
    return out;
}

std::vector<float> buildShadowDiscMesh() {
    // Horizontal quad on XZ plane; normal stores local UV (-1..1) in x,z
    std::vector<float> out;
    pushTri(out, {-0.5f, 0,  0.5f}, {-1, 1,  1},
                 { 0.5f, 0,  0.5f}, { 1, 1,  1},
                 { 0.5f, 0, -0.5f}, { 1, 1, -1});
    pushTri(out, {-0.5f, 0,  0.5f}, {-1, 1,  1},
                 { 0.5f, 0, -0.5f}, { 1, 1, -1},
                 {-0.5f, 0, -0.5f}, {-1, 1, -1});
    return out;
}

constexpr float QUAD_VERTS[] = {
    -0.5f, -0.5f,   0.5f, -0.5f,   0.5f,  0.5f,
    -0.5f, -0.5f,   0.5f,  0.5f,  -0.5f,  0.5f,
};

// ---------------- SHADERS ----------------

const char* VS_SKY = R"(#version 300 es
precision mediump float;
out vec2 vUv;
void main() {
    vec2 p = vec2((gl_VertexID == 1) ? 3.0 : -1.0, (gl_VertexID == 2) ? 3.0 : -1.0);
    vUv = p * 0.5 + 0.5;
    gl_Position = vec4(p, 0.999, 1.0);
}
)";

const char* FS_SKY = R"(#version 300 es
precision mediump float;
in vec2 vUv;
out vec4 fragColor;
void main() {
    float y = clamp(vUv.y, 0.0, 1.0);
    vec3 zenith  = vec3(0.03, 0.05, 0.14);
    vec3 mid     = vec3(0.08, 0.14, 0.28);
    vec3 horizon = vec3(0.22, 0.30, 0.48);
    vec3 col = mix(horizon, mid, smoothstep(0.35, 0.65, y));
    col = mix(col, zenith, smoothstep(0.60, 0.98, y));

    // Subtle glowing sun/horizon bloom
    vec2 sunPos = vec2(0.5, 0.52);
    float d = length((vUv - sunPos) * vec2(1.0, 1.8));
    col += vec3(0.35, 0.45, 0.70) * exp(-d * 4.5) * 0.45;
    fragColor = vec4(col, 1.0);
}
)";

const char* VS_TRACK = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 aPos;
uniform mat4 uViewProj;
out vec3 vWorldPos;
void main() {
    vWorldPos = aPos;
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
)";

const char* FS_TRACK = R"(#version 300 es
precision highp float;
in vec3 vWorldPos;
uniform vec3 uEyePos;
uniform float uDist;
out vec4 fragColor;

void main() {
    float x = vWorldPos.x;
    float z = vWorldPos.z - uDist;

    // Metallic dark deck with subtle panel grid
    vec3 base = vec3(0.09, 0.11, 0.16);
    float gx = abs(fract(x * 0.5) - 0.5);
    float gz = abs(fract(z * 0.25) - 0.5);
    float panelLine = smoothstep(0.47, 0.50, max(gx, gz));
    base = mix(base, vec3(0.14, 0.18, 0.25), panelLine * 0.6);

    // Subtle alternating lane tint
    float laneTint = smoothstep(1.9, 2.2, abs(x));
    base += vec3(0.015, 0.02, 0.03) * laneTint;

    // Glowing center dashed divider
    float centerDash = smoothstep(0.08, 0.03, abs(x)) * step(0.45, fract(z * 0.25));
    base += vec3(0.20, 0.75, 1.0) * centerDash * 0.65;

    // Glowing neon edge strips
    float edgeGlow = smoothstep(3.85, 4.18, abs(x));
    base += vec3(0.15, 0.68, 1.0) * edgeGlow * 0.95;

    // Specular sheen from horizon light
    vec3 V = normalize(uEyePos - vWorldPos);
    vec3 L = normalize(vec3(0.15, 0.45, -0.88));
    vec3 H = normalize(V + L);
    float spec = pow(max(dot(vec3(0.0, 1.0, 0.0), H), 0.0), 48.0);
    base += vec3(0.35, 0.50, 0.75) * spec * 0.45;

    // Horizon fog
    float fog = clamp((-vWorldPos.z - 28.0) / 58.0, 0.0, 1.0);
    vec3 fogCol = vec3(0.14, 0.20, 0.34);
    base = mix(base, fogCol, fog * 0.92);

    fragColor = vec4(base, 1.0);
}
)";

const char* VS_3D = R"(#version 300 es
precision highp float;

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 iPos;
layout(location = 3) in vec3 iScale;
layout(location = 4) in vec4 iColor;
layout(location = 5) in vec2 iMat; // x = metallic, y = emissive

uniform mat4 uViewProj;

out vec3 vWorldPos;
out vec3 vNormal;
out vec4 vColor;
out vec2 vMat;

void main() {
    vec3 worldPos = aPos * iScale + iPos;
    vWorldPos = worldPos;
    vNormal = normalize(aNormal / max(iScale, vec3(0.001)));
    vColor = iColor;
    vMat = iMat;
    gl_Position = uViewProj * vec4(worldPos, 1.0);
}
)";

const char* FS_3D = R"(#version 300 es
precision highp float;

in vec3 vWorldPos;
in vec3 vNormal;
in vec4 vColor;
in vec2 vMat;

uniform vec3 uEyePos;

out vec4 fragColor;

void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uEyePos - vWorldPos);
    vec3 L = normalize(vec3(0.45, 0.85, 0.40));
    vec3 H = normalize(L + V);

    float metallic = vMat.x;
    float emissive = vMat.y;

    // Hemisphere ambient (sky top + deck bounce)
    float hemi = N.y * 0.5 + 0.5;
    vec3 ambient = mix(vec3(0.16, 0.18, 0.26), vec3(0.38, 0.46, 0.62), hemi);

    // Key diffuse + Blinn-Phong specular
    float ndotl = max(dot(N, L), 0.0);
    vec3 diffuse = vec3(1.0, 0.97, 0.92) * ndotl * 0.85;

    float shininess = mix(18.0, 72.0, metallic);
    float spec = pow(max(dot(N, H), 0.0), shininess) * mix(0.25, 1.15, metallic);
    vec3 specCol = mix(vec3(1.0), vColor.rgb, metallic * 0.5) * spec;

    // Fresnel rim light for crisp AAA silhouette separation
    float fresnel = pow(1.0 - max(dot(N, V), 0.0), 3.0);
    vec3 rimCol = vec3(0.45, 0.72, 1.0) * fresnel * (0.30 + 0.35 * metallic);

    vec3 lit = vColor.rgb * (ambient + diffuse) + specCol + rimCol;
    vec3 col = mix(lit, vColor.rgb * 1.35, emissive);

    // Atmospheric horizon fog
    float fog = clamp((-vWorldPos.z - 32.0) / 62.0, 0.0, 1.0);
    vec3 fogCol = vec3(0.14, 0.20, 0.34);
    col = mix(col, fogCol, fog * 0.88);

    fragColor = vec4(col, vColor.a);
}
)";

const char* VS_GATE = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 iPos;
layout(location = 3) in vec3 iScale;
layout(location = 4) in vec4 iColor;
layout(location = 5) in vec2 iMat;

uniform mat4 uViewProj;
out vec2 vLocalUv;
out vec4 vColor;

void main() {
    vec3 worldPos = aPos * iScale + iPos;
    vLocalUv = aPos.xy + 0.5;
    vColor = iColor;
    gl_Position = uViewProj * vec4(worldPos, 1.0);
}
)";

const char* FS_GATE = R"(#version 300 es
precision mediump float;
in vec2 vLocalUv;
in vec4 vColor;
uniform float uTime;
out vec4 fragColor;

void main() {
    float scan = 0.82 + 0.18 * sin(vLocalUv.y * 55.0 - uTime * 8.0);
    float edgeX = smoothstep(0.0, 0.08, vLocalUv.x) * smoothstep(0.0, 0.08, 1.0 - vLocalUv.x);
    float edgeY = smoothstep(0.0, 0.08, vLocalUv.y) * smoothstep(0.0, 0.08, 1.0 - vLocalUv.y);
    float border = 1.0 - edgeX * edgeY;

    vec3 col = vColor.rgb * scan + vec3(0.65) * border;
    float alpha = clamp(vColor.a * scan + border * 0.45, 0.0, 0.92);
    fragColor = vec4(col, alpha);
}
)";

const char* VS_SHADOW = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 iPos;
layout(location = 3) in vec3 iScale;
layout(location = 4) in vec4 iColor;
layout(location = 5) in vec2 iMat;

uniform mat4 uViewProj;
out vec2 vUv;
out float vAlpha;

void main() {
    vec3 worldPos = aPos * iScale + iPos;
    vUv = aNormal.xz;
    vAlpha = iColor.a;
    gl_Position = uViewProj * vec4(worldPos, 1.0);
}
)";

const char* FS_SHADOW = R"(#version 300 es
precision mediump float;
in vec2 vUv;
in float vAlpha;
out vec4 fragColor;
void main() {
    float d = length(vUv);
    float a = (1.0 - smoothstep(0.15, 1.0, d)) * vAlpha;
    if (a < 0.01) discard;
    fragColor = vec4(0.01, 0.02, 0.05, a);
}
)";

const char* VS_2D = R"(#version 300 es
precision mediump float;
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec3 iPos;
layout(location = 2) in vec3 iScale;
layout(location = 3) in vec4 iColor;
layout(location = 4) in vec2 iMat;
out vec4 vColor;
void main() {
    vec2 p = aPos * iScale.xy + iPos.xy;
    vColor = iColor;
    gl_Position = vec4(p, 0.0, 1.0);
}
)";

const char* FS_2D = R"(#version 300 es
precision mediump float;
in vec4 vColor;
out vec4 fragColor;
void main() {
    fragColor = vColor;
}
)";

const char* FS_BLUR = R"(#version 300 es
precision mediump float;
in vec2 vUv;
uniform sampler2D uTex;
uniform vec2 uDir;
uniform float uThreshold;
out vec4 fragColor;

vec3 sampleBright(vec2 uv) {
    vec3 c = texture(uTex, uv).rgb;
    if (uThreshold > 0.0) {
        float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
        float m = smoothstep(uThreshold, uThreshold + 0.25, lum);
        return c * m;
    }
    return c;
}

void main() {
    float w[5] = float[](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);
    vec3 res = sampleBright(vUv) * w[0];
    for (int i = 1; i < 5; ++i) {
        vec2 off = uDir * float(i);
        res += sampleBright(vUv + off) * w[i];
        res += sampleBright(vUv - off) * w[i];
    }
    fragColor = vec4(res, 1.0);
}
)";

const char* FS_COMPOSITE = R"(#version 300 es
precision mediump float;
in vec2 vUv;
uniform sampler2D uScene;
uniform sampler2D uBloom;
out vec4 fragColor;

vec3 acesToneMap(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec3 scene = texture(uScene, vUv).rgb;
    vec3 bloom = texture(uBloom, vUv).rgb;
    vec3 col = scene + bloom * 0.65;
    col = acesToneMap(col * 1.12);

    // Subtle cinematic vignette
    vec2 centered = vUv * 2.0 - 1.0;
    float vig = 1.0 - dot(centered, centered) * 0.18;
    col *= clamp(vig, 0.65, 1.0);

    fragColor = vec4(col, 1.0);
}
)";

// 5x7 bitmap font
const uint8_t* glyph5x7(char c) {
    static const uint8_t EMPTY[7] = {0,0,0,0,0,0,0};
    static const uint8_t DIGITS[10][7] = {
        {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E},
        {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E},
        {0x0E,0x11,0x01,0x06,0x08,0x10,0x1F},
        {0x1F,0x02,0x04,0x06,0x01,0x11,0x0E},
        {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02},
        {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E},
        {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E},
        {0x1F,0x01,0x02,0x04,0x08,0x08,0x08},
        {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E},
        {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C},
    };
    static const uint8_t PLUS[7]  = {0x00,0x04,0x04,0x1F,0x04,0x04,0x00};
    static const uint8_t MINUS[7] = {0x00,0x00,0x00,0x1F,0x00,0x00,0x00};
    static const uint8_t MUL[7]   = {0x00,0x11,0x0A,0x04,0x0A,0x11,0x00};
    static const uint8_t SLASH[7] = {0x01,0x02,0x02,0x04,0x08,0x08,0x10};
    static const uint8_t CH_A[7]  = {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11};
    static const uint8_t CH_C[7]  = {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E};
    static const uint8_t CH_D[7]  = {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E};
    static const uint8_t CH_E[7]  = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F};
    static const uint8_t CH_F[7]  = {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10};
    static const uint8_t CH_G[7]  = {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F};
    static const uint8_t CH_I[7]  = {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E};
    static const uint8_t CH_M[7]  = {0x11,0x1B,0x15,0x15,0x11,0x11,0x11};
    static const uint8_t CH_O[7]  = {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E};
    static const uint8_t CH_P[7]  = {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10};
    static const uint8_t CH_Q[7]  = {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D};
    static const uint8_t CH_R[7]  = {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11};
    static const uint8_t CH_S[7]  = {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E};
    static const uint8_t CH_T[7]  = {0x1F,0x04,0x04,0x04,0x04,0x04,0x04};
    static const uint8_t CH_U[7]  = {0x11,0x11,0x11,0x11,0x11,0x11,0x0E};
    static const uint8_t CH_V[7]  = {0x11,0x11,0x11,0x11,0x11,0x0A,0x04};
    static const uint8_t CH_W[7]  = {0x11,0x11,0x11,0x15,0x15,0x1B,0x11};
    static const uint8_t COLON[7] = {0x00,0x04,0x00,0x00,0x00,0x04,0x00};

    if (c >= '0' && c <= '9') return DIGITS[c - '0'];
    switch (c) {
        case '+': return PLUS;
        case '-': return MINUS;
        case 'x': case 'X': return MUL;
        case '/': return SLASH;
        case 'A': return CH_A;
        case 'C': return CH_C;
        case 'D': return CH_D;
        case 'E': return CH_E;
        case 'F': return CH_F;
        case 'G': return CH_G;
        case 'I': return CH_I;
        case 'M': return CH_M;
        case 'O': return CH_O;
        case 'P': return CH_P;
        case 'Q': return CH_Q;
        case 'R': return CH_R;
        case 'S': return CH_S;
        case 'T': return CH_T;
        case 'U': return CH_U;
        case 'V': return CH_V;
        case 'W': return CH_W;
        case ':': return COLON;
        default:  return EMPTY;
    }
}

} // namespace

GLuint Renderer::compileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        LOGE("Shader compile error: %s", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

GLuint Renderer::linkProgram(const char* vsSrc, const char* fsSrc) {
    GLuint vs = compileShader(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fsSrc);
    if (!vs || !fs) return 0;

    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        LOGE("Program link error: %s", log);
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

void Renderer::setupInstancedMesh(MeshGPU& mesh, const std::vector<float>& verts) {
    mesh.vertexCount = static_cast<GLsizei>(verts.size() / 6);
    glGenVertexArrays(1, &mesh.vao);
    glBindVertexArray(mesh.vao);

    glGenBuffers(1, &mesh.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(verts.size() * sizeof(float)),
                 verts.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));

    glBindBuffer(GL_ARRAY_BUFFER, vboInstances_);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void*)offsetof(InstanceData, px));
    glVertexAttribDivisor(2, 1);

    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void*)offsetof(InstanceData, sx));
    glVertexAttribDivisor(3, 1);

    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void*)offsetof(InstanceData, r));
    glVertexAttribDivisor(4, 1);

    glEnableVertexAttribArray(5);
    glVertexAttribPointer(5, 2, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void*)offsetof(InstanceData, metallic));
    glVertexAttribDivisor(5, 1);

    glBindVertexArray(0);
}

bool Renderer::loadAssetMesh(AAssetManager* mgr, const char* assetPath, MeshGPU& outMesh, bool rotateXNeg90) {
    if (!mgr) return false;
    AAsset* asset = AAssetManager_open(mgr, assetPath, AASSET_MODE_BUFFER);
    if (!asset) {
        LOGE("Failed to open asset: %s", assetPath);
        return false;
    }
    size_t len = static_cast<size_t>(AAsset_getLength(asset));
    std::vector<uint8_t> buf(len);
    AAsset_read(asset, buf.data(), len);
    AAsset_close(asset);

    std::vector<float> verts;
    if (!loadGlbTriangles(buf.data(), buf.size(), verts, rotateXNeg90)) {
        LOGE("Failed to parse GLB: %s", assetPath);
        return false;
    }
    setupInstancedMesh(outMesh, verts);
    return true;
}

void Renderer::destroyPostFbos() {
    if (fboScene_) glDeleteFramebuffers(1, &fboScene_);
    if (texScene_) glDeleteTextures(1, &texScene_);
    if (rboDepth_) glDeleteRenderbuffers(1, &rboDepth_);
    if (fboBloom_[0]) glDeleteFramebuffers(2, fboBloom_);
    if (texBloom_[0]) glDeleteTextures(2, texBloom_);
    fboScene_ = texScene_ = rboDepth_ = 0;
    fboBloom_[0] = fboBloom_[1] = texBloom_[0] = texBloom_[1] = 0;
}

void Renderer::createPostFbos(int w, int h) {
    destroyPostFbos();
    bloomW_ = std::max(1, w / 4);
    bloomH_ = std::max(1, h / 4);

    // Scene color + depth FBO
    glGenFramebuffers(1, &fboScene_);
    glBindFramebuffer(GL_FRAMEBUFFER, fboScene_);

    glGenTextures(1, &texScene_);
    glBindTexture(GL_TEXTURE_2D, texScene_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texScene_, 0);

    glGenRenderbuffers(1, &rboDepth_);
    glBindRenderbuffer(GL_RENDERBUFFER, rboDepth_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rboDepth_);

    // Ping-pong bloom FBOs
    glGenFramebuffers(2, fboBloom_);
    glGenTextures(2, texBloom_);
    for (int i = 0; i < 2; ++i) {
        glBindFramebuffer(GL_FRAMEBUFFER, fboBloom_[i]);
        glBindTexture(GL_TEXTURE_2D, texBloom_[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, bloomW_, bloomH_, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texBloom_[i], 0);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

bool Renderer::init(AAssetManager* assetManager) {
    progSky_       = linkProgram(VS_SKY, FS_SKY);
    progTrack_     = linkProgram(VS_TRACK, FS_TRACK);
    prog3D_        = linkProgram(VS_3D, FS_3D);
    progGate_      = linkProgram(VS_GATE, FS_GATE);
    progShadow_    = linkProgram(VS_SHADOW, FS_SHADOW);
    progBlur_      = linkProgram(VS_SKY, FS_BLUR);
    progComposite_ = linkProgram(VS_SKY, FS_COMPOSITE);
    prog2D_        = linkProgram(VS_2D, FS_2D);

    if (!progSky_ || !progTrack_ || !prog3D_ || !progGate_ || !progShadow_ ||
        !progBlur_ || !progComposite_ || !prog2D_) {
        return false;
    }

    loc3DViewProj_     = glGetUniformLocation(prog3D_, "uViewProj");
    loc3DEyePos_       = glGetUniformLocation(prog3D_, "uEyePos");
    locTrackViewProj_  = glGetUniformLocation(progTrack_, "uViewProj");
    locTrackEyePos_    = glGetUniformLocation(progTrack_, "uEyePos");
    locTrackDist_      = glGetUniformLocation(progTrack_, "uDist");
    locGateViewProj_   = glGetUniformLocation(progGate_, "uViewProj");
    locGateTime_       = glGetUniformLocation(progGate_, "uTime");
    locShadowViewProj_ = glGetUniformLocation(progShadow_, "uViewProj");
    locBlurTex_        = glGetUniformLocation(progBlur_, "uTex");
    locBlurDir_        = glGetUniformLocation(progBlur_, "uDir");
    locBlurThreshold_  = glGetUniformLocation(progBlur_, "uThreshold");
    locCompScene_      = glGetUniformLocation(progComposite_, "uScene");
    locCompBloom_      = glGetUniformLocation(progComposite_, "uBloom");

    glGenBuffers(1, &vboInstances_);
    glBindBuffer(GL_ARRAY_BUFFER, vboInstances_);
    glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);

    setupInstancedMesh(meshBox_, buildBoxMesh());
    setupInstancedMesh(meshSphere_, buildSphereMesh());
    setupInstancedMesh(meshCylinder_, buildCylinderMesh());
    setupInstancedMesh(meshShadow_, buildShadowDiscMesh());

    hasTrooperMesh_ = loadAssetMesh(assetManager, "models/cesium_man.glb", meshTrooper_, true);
    hasEnemyMesh_   = loadAssetMesh(assetManager, "models/damaged_helmet.glb", meshEnemy_, false);

    glGenVertexArrays(1, &vaoFullscreen_);

    // Procedural track deck quad
    float hw = TRACK_HALF_WIDTH + 0.15f;
    float trackVerts[18] = {
        -hw, 0.0f,  15.0f,   hw, 0.0f,  15.0f,   hw, 0.0f, -95.0f,
        -hw, 0.0f,  15.0f,   hw, 0.0f, -95.0f,  -hw, 0.0f, -95.0f,
    };
    glGenVertexArrays(1, &vaoTrack_);
    glBindVertexArray(vaoTrack_);
    glGenBuffers(1, &vboTrack_);
    glBindBuffer(GL_ARRAY_BUFFER, vboTrack_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(trackVerts), trackVerts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);

    // 2D HUD VAO
    glGenVertexArrays(1, &vao2D_);
    glBindVertexArray(vao2D_);
    glGenBuffers(1, &vboQuad_);
    glBindBuffer(GL_ARRAY_BUFFER, vboQuad_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(QUAD_VERTS), QUAD_VERTS, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

    glBindBuffer(GL_ARRAY_BUFFER, vboInstances_);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void*)offsetof(InstanceData, px));
    glVertexAttribDivisor(1, 1);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void*)offsetof(InstanceData, sx));
    glVertexAttribDivisor(2, 1);
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void*)offsetof(InstanceData, r));
    glVertexAttribDivisor(3, 1);
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 2, GL_FLOAT, GL_FALSE, sizeof(InstanceData), (void*)offsetof(InstanceData, metallic));
    glVertexAttribDivisor(4, 1);

    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    return true;
}

void Renderer::shutdown() {
    auto delMesh = [](MeshGPU& m) {
        if (m.vbo) glDeleteBuffers(1, &m.vbo);
        if (m.vao) glDeleteVertexArrays(1, &m.vao);
        m = {};
    };
    delMesh(meshBox_);
    delMesh(meshSphere_);
    delMesh(meshCylinder_);
    delMesh(meshShadow_);
    delMesh(meshTrooper_);
    delMesh(meshEnemy_);
    destroyPostFbos();

    if (vaoFullscreen_) glDeleteVertexArrays(1, &vaoFullscreen_);
    if (vboTrack_) glDeleteBuffers(1, &vboTrack_);
    if (vaoTrack_) glDeleteVertexArrays(1, &vaoTrack_);
    if (vboQuad_) glDeleteBuffers(1, &vboQuad_);
    if (vao2D_) glDeleteVertexArrays(1, &vao2D_);
    if (vboInstances_) glDeleteBuffers(1, &vboInstances_);

    if (progSky_) glDeleteProgram(progSky_);
    if (progTrack_) glDeleteProgram(progTrack_);
    if (prog3D_) glDeleteProgram(prog3D_);
    if (progGate_) glDeleteProgram(progGate_);
    if (progShadow_) glDeleteProgram(progShadow_);
    if (progBlur_) glDeleteProgram(progBlur_);
    if (progComposite_) glDeleteProgram(progComposite_);
    if (prog2D_) glDeleteProgram(prog2D_);

    vaoFullscreen_ = vaoTrack_ = vboTrack_ = vao2D_ = vboQuad_ = vboInstances_ = 0;
    progSky_ = progTrack_ = prog3D_ = progGate_ = progShadow_ = progBlur_ = progComposite_ = prog2D_ = 0;
    hasTrooperMesh_ = hasEnemyMesh_ = false;
}

void Renderer::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    glViewport(0, 0, width_, height_);
    createPostFbos(width_, height_);
}

void Renderer::addInst(std::vector<InstanceData>& list,
                       float px, float py, float pz,
                       float sx, float sy, float sz,
                       float r, float g, float b, float a,
                       float metallic, float emissive) {
    list.push_back({px, py, pz, sx, sy, sz, r, g, b, a, metallic, emissive});
}

void Renderer::drawText3D(const std::string& text,
                          float centerX, float centerY, float z,
                          float pixelSize, const Vec4& color) {
    float charStride = 6.0f * pixelSize;
    float totalW = static_cast<float>(text.size()) * charStride - pixelSize;
    float startX = centerX - totalW * 0.5f;
    float startY = centerY + 3.0f * pixelSize;

    for (size_t i = 0; i < text.size(); ++i) {
        const uint8_t* rows = glyph5x7(text[i]);
        float cx = startX + static_cast<float>(i) * charStride;
        for (int r = 0; r < 7; ++r) {
            for (int c = 0; c < 5; ++c) {
                if (rows[r] & (1 << (4 - c))) {
                    addInst(boxes_,
                            cx + c * pixelSize,
                            startY - r * pixelSize,
                            z,
                            pixelSize * 0.92f, pixelSize * 0.92f, 0.08f,
                            color.x, color.y, color.z, color.w,
                            0.1f, 0.85f);
                }
            }
        }
    }
}

void Renderer::drawText2D(const std::string& text,
                          float ndcX, float ndcY,
                          float pixelW, float pixelH,
                          const Vec4& color, bool centered) {
    float charStride = 6.0f * pixelW;
    float totalW = static_cast<float>(text.size()) * charStride - pixelW;
    float startX = centered ? (ndcX - totalW * 0.5f) : ndcX;

    for (size_t i = 0; i < text.size(); ++i) {
        const uint8_t* rows = glyph5x7(text[i]);
        float cx = startX + static_cast<float>(i) * charStride;
        for (int r = 0; r < 7; ++r) {
            for (int c = 0; c < 5; ++c) {
                if (rows[r] & (1 << (4 - c))) {
                    addInst(hudQuads_,
                            cx + c * pixelW,
                            ndcY - r * pixelH,
                            0.0f,
                            pixelW * 0.92f, pixelH * 0.92f, 1.0f,
                            color.x, color.y, color.z, color.w);
                }
            }
        }
    }
}

void Renderer::render(const Game& game) {
    boxes_.clear();
    spheres_.clear();
    cylinders_.clear();
    troopers_.clear();
    enemies_.clear();
    gates_.clear();
    shadows_.clear();
    hudQuads_.clear();

    // Render 3D scene into offscreen FBO for bloom + ACES post-processing
    glBindFramebuffer(GL_FRAMEBUFFER, fboScene_);
    glViewport(0, 0, width_, height_);
    glClear(GL_DEPTH_BUFFER_BIT);

    // 0. Sky dome gradient
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glUseProgram(progSky_);
    glBindVertexArray(vaoFullscreen_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glEnable(GL_DEPTH_TEST);

    // Camera with subtle shake
    float aspect = static_cast<float>(width_) / static_cast<float>(height_);
    Mat4 proj = Mat4::perspective(0.92f, aspect, 0.2f, 140.0f);
    float shakeX = std::sin(game.time * 55.0f) * game.screenShake * 0.22f;
    float shakeY = std::cos(game.time * 47.0f) * game.screenShake * 0.16f;
    Vec3 eye = {game.playerX * 0.36f + shakeX, 7.6f + shakeY, 9.4f};
    Vec3 target = {game.playerX * 0.20f, 0.9f, -11.5f};
    Mat4 view = Mat4::lookAt(eye, target, {0.0f, 1.0f, 0.0f});
    Mat4 viewProj = proj * view;

    // 1. Procedural Sci-Fi Highway Deck
    glUseProgram(progTrack_);
    glUniformMatrix4fv(locTrackViewProj_, 1, GL_FALSE, viewProj.m);
    glUniform3f(locTrackEyePos_, eye.x, eye.y, eye.z);
    glUniform1f(locTrackDist_, game.distance);
    glBindVertexArray(vaoTrack_);
    glDrawArrays(GL_TRIANGLES, 0, 6);

    // Side guardrails + glowing light pylons + scrolling sci-fi skyline
    addInst(boxes_, -TRACK_HALF_WIDTH - 0.30f, 0.28f, -40.0f, 0.32f, 0.56f, 115.0f, 0.20f, 0.25f, 0.34f, 1.0f, 0.85f, 0.0f);
    addInst(boxes_,  TRACK_HALF_WIDTH + 0.30f, 0.28f, -40.0f, 0.32f, 0.56f, 115.0f, 0.20f, 0.25f, 0.34f, 1.0f, 0.85f, 0.0f);

    float pylonSpacing = 12.0f;
    float pylonOff = std::fmod(game.distance, pylonSpacing);
    for (int i = 0; i < 9; ++i) {
        float pz = 8.0f - i * pylonSpacing + pylonOff;
        for (int side : {-1, 1}) {
            float sx = side * (TRACK_HALF_WIDTH + 0.55f);
            addInst(cylinders_, sx, 1.35f, pz, 0.16f, 2.7f, 0.16f, 0.28f, 0.34f, 0.44f, 1.0f, 0.9f, 0.0f);
            addInst(spheres_, sx, 2.75f, pz, 0.32f, 0.18f, 0.32f, 0.25f, 0.85f, 1.0f, 1.0f, 0.2f, 0.95f);
        }
    }

    float towerSpacing = 16.0f;
    float towerOff = std::fmod(game.distance * 0.85f, towerSpacing);
    int baseIdx = static_cast<int>(std::floor((game.distance * 0.85f) / towerSpacing));
    for (int i = 0; i < 8; ++i) {
        float tz = 10.0f - i * towerSpacing + towerOff;
        int seed = baseIdx + i;
        for (int side : {-1, 1}) {
            float h = 6.0f + static_cast<float>((seed * 7 + (side > 0 ? 3 : 1)) % 11);
            float tx = side * (TRACK_HALF_WIDTH + 5.5f + static_cast<float>((seed * 5) % 5));
            addInst(boxes_, tx, h * 0.5f - 3.5f, tz, 2.6f, h, 2.6f, 0.11f, 0.14f, 0.22f, 1.0f, 0.7f, 0.0f);
            // Glowing neon accent strip on tower
            addInst(boxes_, tx - side * 1.32f, h * 0.5f - 2.0f, tz, 0.10f, h * 0.55f, 0.35f,
                    0.18f, 0.70f, 1.0f, 1.0f, 0.1f, 0.9f);
        }
    }

    // 2. Squad Troopers (armored sci-fi units + contact shadows + muzzle flash)
    int visibleUnits = std::min(game.squadCount, 55);
    for (int i = 0; i < visibleUnits; ++i) {
        Vec2 off = Game::squadOffset(i);
        float ux = game.playerX + off.x;
        float uz = off.y;
        float phase = game.time * 11.0f + i * 0.85f;
        float bob = std::abs(std::sin(phase)) * 0.10f;
        float legSwing = std::sin(phase) * 0.10f;

        // Soft contact shadow
        addInst(shadows_, ux, 0.02f, uz, 0.82f, 1.0f, 0.82f, 0, 0, 0, 0.58f);

        if (hasTrooperMesh_) {
            addInst(troopers_, ux, 0.58f + bob, uz, 1.15f, 1.15f, 1.15f,
                    0.22f, 0.68f, 1.0f, 1.0f, 0.78f, 0.0f);
        } else {
            addInst(cylinders_, ux - 0.10f, 0.22f, uz + legSwing, 0.12f, 0.42f, 0.12f, 0.12f, 0.22f, 0.35f, 1.0f, 0.6f, 0.0f);
            addInst(cylinders_, ux + 0.10f, 0.22f, uz - legSwing, 0.12f, 0.42f, 0.12f, 0.12f, 0.22f, 0.35f, 1.0f, 0.6f, 0.0f);
            addInst(boxes_, ux, 0.58f + bob, uz, 0.38f, 0.44f, 0.26f, 0.16f, 0.62f, 0.98f, 1.0f, 0.75f, 0.0f);
            addInst(spheres_, ux, 0.97f + bob, uz, 0.30f, 0.30f, 0.30f, 0.88f, 0.92f, 0.98f, 1.0f, 0.85f, 0.0f);
        }
        // Plasma rifle + muzzle flash
        addInst(boxes_, ux + 0.24f, 0.58f + bob, uz - 0.26f, 0.09f, 0.11f, 0.48f, 0.18f, 0.22f, 0.28f, 1.0f, 0.9f, 0.0f);
        if (game.muzzleFlash > 0.2f && i < 12) {
            float fs = 0.24f * game.muzzleFlash;
            addInst(spheres_, ux + 0.24f, 0.58f + bob, uz - 0.55f, fs, fs, fs * 1.4f, 1.0f, 0.92f, 0.40f, 1.0f, 0.0f, 1.0f);
        }
    }

    // 3. Plasma Bolts
    for (const auto& b : game.bullets) {
        if (!b.alive) continue;
        addInst(spheres_, b.x, b.y, b.z, 0.13f, 0.13f, 0.65f, 1.0f, 0.92f, 0.30f, 1.0f, 0.0f, 1.0f);
    }

    // 4. Cybernetic Enemies & Bosses
    for (const auto& e : game.enemies) {
        if (!e.alive) continue;
        float sc = e.isBoss ? 1.95f : 1.0f;
        float flash = e.hitFlash;
        float r = flash > 0.0f ? 1.0f : (e.isBoss ? 0.72f : 0.85f);
        float g = flash > 0.0f ? 1.0f : (e.isBoss ? 0.10f : 0.18f);
        float b = flash > 0.0f ? 1.0f : (e.isBoss ? 0.36f : 0.22f);

        float bob = std::abs(std::sin(game.time * 8.5f + e.x)) * 0.10f * sc;
        addInst(shadows_, e.x, 0.02f, e.z, 1.05f * sc, 1.0f, 1.05f * sc, 0, 0, 0, 0.62f);

        if (hasEnemyMesh_) {
            addInst(enemies_, e.x, 0.72f * sc + bob, e.z, 1.15f * sc, 1.15f * sc, 1.15f * sc,
                    r, g, b, 1.0f, 0.92f, flash * 0.65f);
            // Glowing hover thrusters / core
            addInst(spheres_, e.x, 0.22f * sc + bob, e.z, 0.24f * sc, 0.14f * sc, 0.24f * sc,
                    1.0f, 0.28f, 0.18f, 1.0f, 0.0f, 1.0f);
        } else {
            addInst(boxes_, e.x, 0.56f * sc + bob, e.z, 0.54f * sc, 0.68f * sc, 0.38f * sc, r, g, b, 1.0f, 0.75f, flash * 0.6f);
            addInst(spheres_, e.x, 1.12f * sc + bob, e.z, 0.38f * sc, 0.36f * sc, 0.38f * sc, 0.16f, 0.15f, 0.20f, 1.0f, 0.85f, 0.0f);
        }

        if (e.isBoss || e.hp < e.maxHp) {
            float ratio = std::max(0.0f, e.hp / e.maxHp);
            float barW = 0.85f * sc;
            addInst(boxes_, e.x, 1.56f * sc, e.z, barW, 0.11f, 0.06f, 0.10f, 0.10f, 0.14f, 1.0f, 0.1f, 0.2f);
            addInst(boxes_, e.x - barW * 0.5f * (1.0f - ratio), 1.56f * sc, e.z + 0.04f,
                    barW * ratio, 0.11f, 0.06f, 0.22f, 0.96f, 0.45f, 1.0f, 0.0f, 0.95f);
        }
    }

    // 5. Cylindrical Ribbed Sci-Fi Reward Barrels
    for (const auto& br : game.barrels) {
        if (!br.alive) continue;
        float flash = br.hitFlash;
        addInst(shadows_, br.x, 0.02f, br.z, 1.25f, 1.0f, 1.25f, 0, 0, 0, 0.55f);
        // Main cylinder
        addInst(cylinders_, br.x, 0.62f, br.z, 0.92f, 1.18f, 0.92f,
                flash > 0 ? 1.0f : 0.92f, flash > 0 ? 1.0f : 0.52f, flash > 0 ? 1.0f : 0.12f,
                1.0f, 0.75f, flash * 0.7f);
        // Metallic ribs
        addInst(cylinders_, br.x, 0.28f, br.z, 0.98f, 0.14f, 0.98f, 0.22f, 0.25f, 0.32f, 1.0f, 0.95f, 0.0f);
        addInst(cylinders_, br.x, 0.96f, br.z, 0.98f, 0.14f, 0.98f, 0.22f, 0.25f, 0.32f, 1.0f, 0.95f, 0.0f);
        // Glowing center energy band
        addInst(cylinders_, br.x, 0.62f, br.z, 0.96f, 0.18f, 0.96f, 1.0f, 0.88f, 0.28f, 1.0f, 0.1f, 0.95f);
        drawText3D(std::to_string(static_cast<int>(std::ceil(br.hp))),
                   br.x, 1.60f, br.z + 0.12f, 0.085f, {1.0f, 0.95f, 0.55f, 1.0f});
    }

    // 6. Glowing Particles
    for (const auto& p : game.particles) {
        addInst(spheres_, p.x, p.y, p.z, p.size, p.size, p.size,
                p.color.x, p.color.y, p.color.z, 1.0f, 0.0f, 1.0f);
    }

    // 7. Futuristic Holographic Gates
    for (const auto& g : game.gates) {
        if (g.triggered) continue;
        float leftX = g.x - g.halfWidth;
        float rightX = g.x + g.halfWidth;
        Vec4 col = g.isGood ? Vec4{0.12f, 0.68f, 1.0f, 0.42f} : Vec4{1.0f, 0.18f, 0.24f, 0.42f};

        // Cylindrical metallic side pillars + glowing caps + top arch
        addInst(cylinders_, leftX,  g.height * 0.5f, g.z, 0.22f, g.height, 0.22f, 0.78f, 0.84f, 0.92f, 1.0f, 0.95f, 0.0f);
        addInst(cylinders_, rightX, g.height * 0.5f, g.z, 0.22f, g.height, 0.22f, 0.78f, 0.84f, 0.92f, 1.0f, 0.95f, 0.0f);
        addInst(spheres_, leftX,  g.height + 0.06f, g.z, 0.28f, 0.28f, 0.28f, col.x, col.y, col.z, 1.0f, 0.2f, 0.95f);
        addInst(spheres_, rightX, g.height + 0.06f, g.z, 0.28f, 0.28f, 0.28f, col.x, col.y, col.z, 1.0f, 0.2f, 0.95f);
        addInst(boxes_, g.x, g.height, g.z, g.halfWidth * 2.0f, 0.18f, 0.20f, col.x, col.y, col.z, 1.0f, 0.5f, 0.85f);

        drawText3D(g.label(), g.x, g.height * 0.56f, g.z + 0.16f, 0.115f, {1.0f, 1.0f, 1.0f, 1.0f});
        addInst(gates_, g.x, g.height * 0.5f, g.z, g.halfWidth * 2.0f - 0.18f, g.height - 0.12f, 0.06f,
                col.x, col.y, col.z, col.w);
    }

    // Flush soft contact shadows
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glUseProgram(progShadow_);
    glUniformMatrix4fv(locShadowViewProj_, 1, GL_FALSE, viewProj.m);
    flushMesh(meshShadow_, shadows_);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);

    // Flush opaque 3D meshes
    glUseProgram(prog3D_);
    glUniformMatrix4fv(loc3DViewProj_, 1, GL_FALSE, viewProj.m);
    glUniform3f(loc3DEyePos_, eye.x, eye.y, eye.z);
    flushMesh(meshBox_, boxes_);
    flushMesh(meshSphere_, spheres_);
    flushMesh(meshCylinder_, cylinders_);
    if (hasTrooperMesh_) flushMesh(meshTrooper_, troopers_);
    if (hasEnemyMesh_) flushMesh(meshEnemy_, enemies_);

    // Flush holographic gates
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glUseProgram(progGate_);
    glUniformMatrix4fv(locGateViewProj_, 1, GL_FALSE, viewProj.m);
    glUniform1f(locGateTime_, game.time);
    flushMesh(meshBox_, gates_);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);

    // Post-processing: Bloom (horizontal bright-extract + vertical blur) -> ACES Composite
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(vaoFullscreen_);

    // Pass 1: bright extract + horizontal blur
    glBindFramebuffer(GL_FRAMEBUFFER, fboBloom_[0]);
    glViewport(0, 0, bloomW_, bloomH_);
    glUseProgram(progBlur_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texScene_);
    glUniform1i(locBlurTex_, 0);
    glUniform2f(locBlurDir_, 1.5f / static_cast<float>(bloomW_), 0.0f);
    glUniform1f(locBlurThreshold_, 0.62f);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    // Pass 2: vertical blur
    glBindFramebuffer(GL_FRAMEBUFFER, fboBloom_[1]);
    glBindTexture(GL_TEXTURE_2D, texBloom_[0]);
    glUniform2f(locBlurDir_, 0.0f, 1.5f / static_cast<float>(bloomH_));
    glUniform1f(locBlurThreshold_, 0.0f);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    // Pass 3: ACES Filmic Composite + Bloom + Vignette to screen
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width_, height_);
    glUseProgram(progComposite_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texScene_);
    glUniform1i(locCompScene_, 0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, texBloom_[1]);
    glUniform1i(locCompBloom_, 1);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glEnable(GL_DEPTH_TEST);

    // 8. Sleek Glass 2D HUD
    float pw = 0.0115f;
    float ph = pw * aspect;
    // Top-left glass card
    addInst(hudQuads_, -0.58f, 0.83f, 0.0f, 0.78f, 0.24f, 1.0f, 0.04f, 0.07f, 0.14f, 0.72f);
    addInst(hudQuads_, -0.58f, 0.95f, 0.0f, 0.78f, 0.008f, 1.0f, 0.20f, 0.80f, 1.0f, 0.95f);
    drawText2D("SQUAD:" + std::to_string(game.squadCount), -0.92f, 0.90f, pw, ph, {0.35f, 0.90f, 1.0f, 1.0f});
    drawText2D("SCORE:" + std::to_string(game.score), -0.92f, 0.79f, pw, ph, {1.0f, 0.90f, 0.32f, 1.0f});

    // Top-right glass card
    addInst(hudQuads_, 0.62f, 0.88f, 0.0f, 0.64f, 0.13f, 1.0f, 0.04f, 0.07f, 0.14f, 0.72f);
    addInst(hudQuads_, 0.62f, 0.95f, 0.0f, 0.64f, 0.008f, 1.0f, 0.95f, 0.35f, 0.45f, 0.95f);
    drawText2D("WAVE:" + std::to_string(game.wave), 0.36f, 0.90f, pw, ph, {0.96f, 0.97f, 1.0f, 1.0f});

    if (game.gameOver) {
        addInst(hudQuads_, 0.0f, 0.0f, 0.0f, 1.65f, 0.46f, 1.0f, 0.04f, 0.06f, 0.12f, 0.86f);
        addInst(hudQuads_, 0.0f, 0.23f, 0.0f, 1.65f, 0.012f, 1.0f, 1.0f, 0.25f, 0.30f, 0.95f);
        drawText2D("GAME OVER", 0.0f, 0.09f, pw * 1.6f, ph * 1.6f, {1.0f, 0.30f, 0.32f, 1.0f}, true);
        drawText2D("TAP TO RESTART", 0.0f, -0.08f, pw * 1.0f, ph * 1.0f, {0.95f, 0.97f, 1.0f, 1.0f}, true);
    }

    flushHud2D();
}

void Renderer::flushMesh(const MeshGPU& mesh, const std::vector<InstanceData>& list) {
    if (list.empty()) return;
    glBindVertexArray(mesh.vao);
    glBindBuffer(GL_ARRAY_BUFFER, vboInstances_);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(list.size() * sizeof(InstanceData)),
                 list.data(), GL_DYNAMIC_DRAW);
    glDrawArraysInstanced(GL_TRIANGLES, 0, mesh.vertexCount, static_cast<GLsizei>(list.size()));
    glBindVertexArray(0);
}

void Renderer::flushHud2D() {
    if (hudQuads_.empty()) return;
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(prog2D_);
    glBindVertexArray(vao2D_);
    glBindBuffer(GL_ARRAY_BUFFER, vboInstances_);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(hudQuads_.size() * sizeof(InstanceData)),
                 hudQuads_.data(), GL_DYNAMIC_DRAW);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(hudQuads_.size()));
    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);
}
