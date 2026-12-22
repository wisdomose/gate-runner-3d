#include "renderer.h"

#include <algorithm>
#include <android/log.h>
#include <cmath>

#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "GateRunner3D", __VA_ARGS__)

namespace {

// Unit cube: 36 vertices (pos xyz + normal xyz)
constexpr float CUBE_VERTS[] = {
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

constexpr float QUAD_VERTS[] = {
    -0.5f, -0.5f,   0.5f, -0.5f,   0.5f,  0.5f,
    -0.5f, -0.5f,   0.5f,  0.5f,  -0.5f,  0.5f,
};

const char* VS_3D = R"(#version 300 es
precision highp float;

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 iPos;
layout(location = 3) in vec3 iScale;
layout(location = 4) in vec4 iColor;

uniform mat4 uViewProj;

out vec3 vNormal;
out vec4 vColor;
out float vWorldZ;

void main() {
    vec3 worldPos = aPos * iScale + iPos;
    vNormal = aNormal;
    vColor = iColor;
    vWorldZ = worldPos.z;
    gl_Position = uViewProj * vec4(worldPos, 1.0);
}
)";

const char* FS_3D = R"(#version 300 es
precision mediump float;

in vec3 vNormal;
in vec4 vColor;
in float vWorldZ;

uniform vec3 uLightDir;

out vec4 fragColor;

void main() {
    vec3 n = normalize(vNormal);
    float diff = max(dot(n, normalize(uLightDir)), 0.0);
    float lit = 0.42 + 0.58 * diff;
    vec3 col = vColor.rgb * lit;

    // Subtle distance fog into sky color
    float fog = clamp((-vWorldZ - 35.0) / 55.0, 0.0, 1.0);
    vec3 sky = vec3(0.09, 0.12, 0.20);
    col = mix(col, sky, fog * 0.85);

    fragColor = vec4(col, vColor.a);
}
)";

const char* VS_2D = R"(#version 300 es
precision mediump float;

layout(location = 0) in vec2 aPos;
layout(location = 1) in vec3 iPos;
layout(location = 2) in vec3 iScale;
layout(location = 3) in vec4 iColor;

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

// Tiny 5x7 bitmap font (each row is 5 bits, MSB = left)
const uint8_t* glyph5x7(char c) {
    static const uint8_t EMPTY[7] = {0,0,0,0,0,0,0};
    static const uint8_t DIGITS[10][7] = {
        {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, // 0
        {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, // 1
        {0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}, // 2
        {0x1F,0x02,0x04,0x06,0x01,0x11,0x0E}, // 3
        {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, // 4
        {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, // 5
        {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, // 6
        {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, // 7
        {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, // 8
        {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}, // 9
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

bool Renderer::init() {
    prog3D_ = linkProgram(VS_3D, FS_3D);
    prog2D_ = linkProgram(VS_2D, FS_2D);
    if (!prog3D_ || !prog2D_) return false;

    locViewProj_ = glGetUniformLocation(prog3D_, "uViewProj");
    locLightDir_ = glGetUniformLocation(prog3D_, "uLightDir");

    // 3D VAO
    glGenVertexArrays(1, &vao3D_);
    glBindVertexArray(vao3D_);

    glGenBuffers(1, &vboCube_);
    glBindBuffer(GL_ARRAY_BUFFER, vboCube_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(CUBE_VERTS), CUBE_VERTS, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));

    glGenBuffers(1, &vboInstances_);
    glBindBuffer(GL_ARRAY_BUFFER, vboInstances_);
    glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(BoxInstance), (void*)offsetof(BoxInstance, px));
    glVertexAttribDivisor(2, 1);

    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(BoxInstance), (void*)offsetof(BoxInstance, sx));
    glVertexAttribDivisor(3, 1);

    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(BoxInstance), (void*)offsetof(BoxInstance, r));
    glVertexAttribDivisor(4, 1);

    // 2D HUD VAO
    glGenVertexArrays(1, &vao2D_);
    glBindVertexArray(vao2D_);

    glGenBuffers(1, &vboQuad_);
    glBindBuffer(GL_ARRAY_BUFFER, vboQuad_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(QUAD_VERTS), QUAD_VERTS, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

    glGenBuffers(1, &vboHudInstances_);
    glBindBuffer(GL_ARRAY_BUFFER, vboHudInstances_);
    glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);

    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(BoxInstance), (void*)offsetof(BoxInstance, px));
    glVertexAttribDivisor(1, 1);

    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(BoxInstance), (void*)offsetof(BoxInstance, sx));
    glVertexAttribDivisor(2, 1);

    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(BoxInstance), (void*)offsetof(BoxInstance, r));
    glVertexAttribDivisor(3, 1);

    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    return true;
}

void Renderer::shutdown() {
    if (vboCube_) glDeleteBuffers(1, &vboCube_);
    if (vboInstances_) glDeleteBuffers(1, &vboInstances_);
    if (vao3D_) glDeleteVertexArrays(1, &vao3D_);
    if (prog3D_) glDeleteProgram(prog3D_);

    if (vboQuad_) glDeleteBuffers(1, &vboQuad_);
    if (vboHudInstances_) glDeleteBuffers(1, &vboHudInstances_);
    if (vao2D_) glDeleteVertexArrays(1, &vao2D_);
    if (prog2D_) glDeleteProgram(prog2D_);

    prog3D_ = prog2D_ = vao3D_ = vao2D_ = 0;
    vboCube_ = vboInstances_ = vboQuad_ = vboHudInstances_ = 0;
}

void Renderer::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    glViewport(0, 0, width_, height_);
}

void Renderer::addBox(std::vector<BoxInstance>& list,
                      float px, float py, float pz,
                      float sx, float sy, float sz,
                      float r, float g, float b, float a) {
    list.push_back({px, py, pz, sx, sy, sz, r, g, b, a});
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
                    addBox(opaqueBoxes_,
                           cx + c * pixelSize,
                           startY - r * pixelSize,
                           z,
                           pixelSize * 0.92f, pixelSize * 0.92f, 0.08f,
                           color.x, color.y, color.z, color.w);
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
                    addBox(hudQuads_,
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
    opaqueBoxes_.clear();
    translucentBoxes_.clear();
    hudQuads_.clear();

    glClearColor(0.09f, 0.12f, 0.20f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    float aspect = static_cast<float>(width_) / static_cast<float>(height_);
    Mat4 proj = Mat4::perspective(0.95f, aspect, 0.2f, 130.0f);
    Vec3 eye = {game.playerX * 0.35f, 7.8f, 9.6f};
    Vec3 target = {game.playerX * 0.2f, 0.8f, -11.0f};
    Mat4 view = Mat4::lookAt(eye, target, {0.0f, 1.0f, 0.0f});
    Mat4 viewProj = proj * view;

    // 1. Track floor + scrolling lane stripes + side rails
    addBox(opaqueBoxes_, 0.0f, -0.25f, -40.0f, TRACK_HALF_WIDTH * 2.0f + 0.4f, 0.5f, 120.0f, 0.18f, 0.21f, 0.29f);
    addBox(opaqueBoxes_, -TRACK_HALF_WIDTH - 0.3f, 0.25f, -40.0f, 0.35f, 0.7f, 120.0f, 0.30f, 0.35f, 0.46f);
    addBox(opaqueBoxes_,  TRACK_HALF_WIDTH + 0.3f, 0.25f, -40.0f, 0.35f, 0.7f, 120.0f, 0.30f, 0.35f, 0.46f);

    float stripeOffset = std::fmod(game.distance, 4.0f);
    for (int i = 0; i < 24; ++i) {
        float sz = 6.0f - i * 4.0f + stripeOffset;
        addBox(opaqueBoxes_, 0.0f, 0.01f, sz, 0.12f, 0.04f, 1.6f, 0.35f, 0.40f, 0.52f);
    }

    // 2. Squad units (capped visually at 55 for crisp silhouette)
    int visibleUnits = std::min(game.squadCount, 55);
    for (int i = 0; i < visibleUnits; ++i) {
        Vec2 off = Game::squadOffset(i);
        float ux = game.playerX + off.x;
        float uz = off.y;
        float bob = std::abs(std::sin(game.time * 10.0f + i * 0.7f)) * 0.12f;

        // Body
        addBox(opaqueBoxes_, ux, 0.48f + bob, uz, 0.38f, 0.65f, 0.32f, 0.18f, 0.65f, 0.98f);
        // Head
        addBox(opaqueBoxes_, ux, 0.95f + bob, uz, 0.28f, 0.28f, 0.28f, 0.95f, 0.82f, 0.70f);
        // Blaster
        addBox(opaqueBoxes_, ux + 0.22f, 0.52f + bob, uz - 0.25f, 0.10f, 0.12f, 0.42f, 0.20f, 0.24f, 0.30f);
    }

    // 3. Bullets
    for (const auto& b : game.bullets) {
        if (!b.alive) continue;
        addBox(opaqueBoxes_, b.x, b.y, b.z, 0.11f, 0.11f, 0.55f, 1.0f, 0.92f, 0.25f);
    }

    // 4. Enemies
    for (const auto& e : game.enemies) {
        if (!e.alive) continue;
        float scale = e.isBoss ? 1.85f : 1.0f;
        float r = e.hitFlash > 0.0f ? 1.0f : (e.isBoss ? 0.85f : 0.92f);
        float g = e.hitFlash > 0.0f ? 1.0f : (e.isBoss ? 0.15f : 0.24f);
        float b = e.hitFlash > 0.0f ? 1.0f : (e.isBoss ? 0.45f : 0.26f);

        float bob = std::abs(std::sin(game.time * 8.0f + e.x)) * 0.10f * scale;
        addBox(opaqueBoxes_, e.x, 0.55f * scale + bob, e.z, 0.55f * scale, 0.85f * scale, 0.45f * scale, r, g, b);
        addBox(opaqueBoxes_, e.x, 1.15f * scale + bob, e.z, 0.38f * scale, 0.38f * scale, 0.38f * scale, r * 0.85f, g * 0.85f, b * 0.85f);

        // Mini HP bar above boss or damaged enemy
        if (e.isBoss || e.hp < e.maxHp) {
            float ratio = std::max(0.0f, e.hp / e.maxHp);
            float barW = 0.8f * scale;
            addBox(opaqueBoxes_, e.x, 1.55f * scale, e.z, barW, 0.10f, 0.06f, 0.15f, 0.15f, 0.18f);
            addBox(opaqueBoxes_, e.x - barW * 0.5f * (1.0f - ratio), 1.55f * scale, e.z + 0.04f,
                   barW * ratio, 0.10f, 0.06f, 0.25f, 0.95f, 0.40f);
        }
    }

    // 5. Shootable reward barrels
    for (const auto& br : game.barrels) {
        if (!br.alive) continue;
        float r = br.hitFlash > 0.0f ? 1.0f : 0.95f;
        float g = br.hitFlash > 0.0f ? 1.0f : 0.62f;
        float b = br.hitFlash > 0.0f ? 1.0f : 0.14f;
        addBox(opaqueBoxes_, br.x, 0.65f, br.z, 0.95f, 1.15f, 0.95f, r, g, b);
        drawText3D(std::to_string(static_cast<int>(std::ceil(br.hp))),
                   br.x, 1.55f, br.z + 0.1f, 0.08f, {1.0f, 0.95f, 0.6f, 1.0f});
    }

    // 6. Particles
    for (const auto& p : game.particles) {
        addBox(opaqueBoxes_, p.x, p.y, p.z, p.size, p.size, p.size,
               p.color.x, p.color.y, p.color.z, 1.0f);
    }

    // 7. Gates (opaque pillars + 3D label + translucent colored field)
    for (const auto& g : game.gates) {
        if (g.triggered) continue;
        float leftX = g.x - g.halfWidth;
        float rightX = g.x + g.halfWidth;
        Vec4 col = g.isGood ? Vec4{0.15f, 0.62f, 1.0f, 0.45f} : Vec4{0.95f, 0.22f, 0.24f, 0.45f};

        // Side pillars + top bar
        addBox(opaqueBoxes_, leftX,  g.height * 0.5f, g.z, 0.18f, g.height, 0.18f, 0.85f, 0.90f, 0.96f);
        addBox(opaqueBoxes_, rightX, g.height * 0.5f, g.z, 0.18f, g.height, 0.18f, 0.85f, 0.90f, 0.96f);
        addBox(opaqueBoxes_, g.x,    g.height,        g.z, g.halfWidth * 2.0f + 0.18f, 0.18f, 0.18f, col.x, col.y, col.z);

        // 3D floating label in front of gate
        drawText3D(g.label(), g.x, g.height * 0.58f, g.z + 0.15f, 0.11f, {1.0f, 1.0f, 1.0f, 1.0f});

        // Translucent energy barrier
        addBox(translucentBoxes_, g.x, g.height * 0.5f, g.z, g.halfWidth * 2.0f - 0.15f, g.height - 0.1f, 0.08f,
               col.x, col.y, col.z, col.w);
    }

    // Flush opaque 3D
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    flushBoxes3D(opaqueBoxes_, viewProj);

    // Flush translucent 3D (gates)
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    flushBoxes3D(translucentBoxes_, viewProj);
    glDepthMask(GL_TRUE);

    // 8. 2D HUD
    float pw = 0.012f;
    float ph = pw * aspect;
    drawText2D("SQUAD:" + std::to_string(game.squadCount), -0.92f, 0.90f, pw, ph, {0.35f, 0.85f, 1.0f, 1.0f});
    drawText2D("SCORE:" + std::to_string(game.score), -0.92f, 0.78f, pw, ph, {1.0f, 0.92f, 0.35f, 1.0f});
    drawText2D("WAVE:" + std::to_string(game.wave), 0.35f, 0.90f, pw, ph, {0.95f, 0.95f, 0.98f, 1.0f});

    if (game.gameOver) {
        addBox(hudQuads_, 0.0f, 0.0f, 0.0f, 1.6f, 0.45f, 1.0f, 0.05f, 0.07f, 0.12f, 0.82f);
        drawText2D("GAME OVER", 0.0f, 0.09f, pw * 1.6f, ph * 1.6f, {1.0f, 0.32f, 0.32f, 1.0f}, true);
        drawText2D("TAP TO RESTART", 0.0f, -0.08f, pw * 1.0f, ph * 1.0f, {0.95f, 0.95f, 1.0f, 1.0f}, true);
    }

    flushHud2D();
}

void Renderer::flushBoxes3D(const std::vector<BoxInstance>& list, const Mat4& viewProj) {
    if (list.empty()) return;
    glUseProgram(prog3D_);
    glUniformMatrix4fv(locViewProj_, 1, GL_FALSE, viewProj.m);
    glUniform3f(locLightDir_, 0.45f, 0.85f, 0.55f);

    glBindVertexArray(vao3D_);
    glBindBuffer(GL_ARRAY_BUFFER, vboInstances_);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(list.size() * sizeof(BoxInstance)),
                 list.data(), GL_DYNAMIC_DRAW);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 36, static_cast<GLsizei>(list.size()));
    glBindVertexArray(0);
}

void Renderer::flushHud2D() {
    if (hudQuads_.empty()) return;
    glDisable(GL_DEPTH_TEST);
    glUseProgram(prog2D_);
    glBindVertexArray(vao2D_);
    glBindBuffer(GL_ARRAY_BUFFER, vboHudInstances_);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(hudQuads_.size() * sizeof(BoxInstance)),
                 hudQuads_.data(), GL_DYNAMIC_DRAW);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, static_cast<GLsizei>(hudQuads_.size()));
    glBindVertexArray(0);
    glEnable(GL_DEPTH_TEST);
}
