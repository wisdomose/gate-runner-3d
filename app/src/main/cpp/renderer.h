#pragma once

#include "game.h"
#include "math3d.h"
#include <GLES3/gl3.h>
#include <string>
#include <vector>

struct BoxInstance {
    float px, py, pz;
    float sx, sy, sz;
    float r, g, b, a;
};

class Renderer {
public:
    bool init();
    void shutdown();
    void resize(int width, int height);
    void render(const Game& game);

private:
    int width_ = 1;
    int height_ = 1;

    // 3D instanced lit cube program
    GLuint prog3D_ = 0;
    GLuint vao3D_ = 0;
    GLuint vboCube_ = 0;
    GLuint vboInstances_ = 0;
    GLint locViewProj_ = -1;
    GLint locLightDir_ = -1;

    // 2D HUD program (screen-space colored quads)
    GLuint prog2D_ = 0;
    GLuint vao2D_ = 0;
    GLuint vboQuad_ = 0;
    GLuint vboHudInstances_ = 0;

    std::vector<BoxInstance> opaqueBoxes_;
    std::vector<BoxInstance> translucentBoxes_;
    std::vector<BoxInstance> hudQuads_;

    GLuint compileShader(GLenum type, const char* src);
    GLuint linkProgram(const char* vsSrc, const char* fsSrc);

    void addBox(std::vector<BoxInstance>& list,
                float px, float py, float pz,
                float sx, float sy, float sz,
                float r, float g, float b, float a = 1.0f);

    void drawText3D(const std::string& text,
                    float centerX, float centerY, float z,
                    float pixelSize, const Vec4& color);

    void drawText2D(const std::string& text,
                    float ndcX, float ndcY,
                    float pixelW, float pixelH,
                    const Vec4& color, bool centered = false);

    void flushBoxes3D(const std::vector<BoxInstance>& list, const Mat4& viewProj);
    void flushHud2D();
};
