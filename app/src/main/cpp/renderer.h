#pragma once

#include "game.h"
#include "math3d.h"
#include <GLES3/gl3.h>
#include <android/asset_manager.h>
#include <string>
#include <vector>

struct InstanceData {
    float px, py, pz;
    float sx, sy, sz;
    float r, g, b, a;
    float metallic;
    float emissive;
};

struct MeshGPU {
    GLuint vao = 0;
    GLuint vbo = 0;
    GLsizei vertexCount = 0;
};

class Renderer {
public:
    bool init(AAssetManager* assetManager);
    void shutdown();
    void resize(int width, int height);
    void render(const Game& game);

private:
    int width_ = 1;
    int height_ = 1;

    // Shaders
    GLuint progSky_ = 0;
    GLuint progTrack_ = 0;
    GLuint prog3D_ = 0;
    GLuint progGate_ = 0;
    GLuint progShadow_ = 0;
    GLuint progBlur_ = 0;
    GLuint progComposite_ = 0;
    GLuint prog2D_ = 0;

    // Uniforms
    GLint loc3DViewProj_ = -1;
    GLint loc3DEyePos_ = -1;
    GLint locTrackViewProj_ = -1;
    GLint locTrackEyePos_ = -1;
    GLint locTrackDist_ = -1;
    GLint locGateViewProj_ = -1;
    GLint locGateTime_ = -1;
    GLint locShadowViewProj_ = -1;
    GLint locBlurTex_ = -1;
    GLint locBlurDir_ = -1;
    GLint locBlurThreshold_ = -1;
    GLint locCompScene_ = -1;
    GLint locCompBloom_ = -1;

    // Post-processing FBOs (Scene + Ping-Pong Bloom)
    GLuint fboScene_ = 0;
    GLuint texScene_ = 0;
    GLuint rboDepth_ = 0;
    GLuint fboBloom_[2] = {0, 0};
    GLuint texBloom_[2] = {0, 0};
    int bloomW_ = 1;
    int bloomH_ = 1;

    // Meshes
    MeshGPU meshBox_;
    MeshGPU meshSphere_;
    MeshGPU meshCylinder_;
    MeshGPU meshShadow_;
    MeshGPU meshTrooper_;
    MeshGPU meshEnemy_;
    bool hasTrooperMesh_ = false;
    bool hasEnemyMesh_ = false;
    GLuint vaoFullscreen_ = 0;
    GLuint vaoTrack_ = 0;
    GLuint vboTrack_ = 0;
    GLuint vao2D_ = 0;
    GLuint vboQuad_ = 0;

    // Shared dynamic instance buffer
    GLuint vboInstances_ = 0;

    // Instance batches
    std::vector<InstanceData> boxes_;
    std::vector<InstanceData> spheres_;
    std::vector<InstanceData> cylinders_;
    std::vector<InstanceData> troopers_;
    std::vector<InstanceData> enemies_;
    std::vector<InstanceData> gates_;
    std::vector<InstanceData> shadows_;
    std::vector<InstanceData> hudQuads_;

    GLuint compileShader(GLenum type, const char* src);
    GLuint linkProgram(const char* vsSrc, const char* fsSrc);
    void setupInstancedMesh(MeshGPU& mesh, const std::vector<float>& verts);
    bool loadAssetMesh(AAssetManager* mgr, const char* assetPath, MeshGPU& outMesh, bool rotateXNeg90);
    void createPostFbos(int w, int h);
    void destroyPostFbos();

    void addInst(std::vector<InstanceData>& list,
                 float px, float py, float pz,
                 float sx, float sy, float sz,
                 float r, float g, float b, float a = 1.0f,
                 float metallic = 0.25f, float emissive = 0.0f);

    void drawText3D(const std::string& text,
                    float centerX, float centerY, float z,
                    float pixelSize, const Vec4& color);

    void drawText2D(const std::string& text,
                    float ndcX, float ndcY,
                    float pixelW, float pixelH,
                    const Vec4& color, bool centered = false);

    void flushMesh(const MeshGPU& mesh, const std::vector<InstanceData>& list);
    void flushHud2D();
};
