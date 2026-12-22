#pragma once

#include "math3d.h"
#include <cstdint>
#include <string>
#include <vector>

constexpr float TRACK_HALF_WIDTH = 4.2f;
constexpr float TRACK_SPEED = 11.0f;

enum class GateOp {
    ADD_SQUAD,
    MUL_SQUAD,
    SUB_SQUAD,
    DIV_SQUAD,
    FIRE_RATE,
    DAMAGE
};

struct Gate {
    float x = 0.0f;
    float z = -50.0f;
    float halfWidth = 1.95f;
    float height = 2.6f;
    GateOp op = GateOp::ADD_SQUAD;
    int value = 5;
    int pairId = 0;
    bool triggered = false;
    bool isGood = true;

    std::string label() const;
};

struct Enemy {
    float x = 0.0f;
    float z = -55.0f;
    float radius = 0.45f;
    float hp = 10.0f;
    float maxHp = 10.0f;
    float speed = 3.5f;
    float hitFlash = 0.0f;
    bool isBoss = false;
    bool alive = true;
};

struct Barrel {
    float x = 0.0f;
    float z = -45.0f;
    float radius = 0.65f;
    float hp = 20.0f;
    float maxHp = 20.0f;
    float hitFlash = 0.0f;
    GateOp rewardOp = GateOp::ADD_SQUAD;
    int rewardValue = 3;
    bool alive = true;
};

struct Bullet {
    float x = 0.0f;
    float y = 0.7f;
    float z = 0.0f;
    float vz = -34.0f;
    float damage = 4.0f;
    bool alive = true;
};

struct Particle {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float vz = 0.0f;
    float life = 0.0f;
    float maxLife = 0.5f;
    float size = 0.15f;
    Vec4 color = {1.0f, 1.0f, 1.0f, 1.0f};
};

class Game {
public:
    Game();

    void reset();
    void update(float dt);
    void onDragDelta(float normalizedDeltaX);
    void onTap();

    // Public read-only state for the renderer
    float playerX = 0.0f;
    float targetX = 0.0f;
    int squadCount = 5;
    float fireRate = 4.5f;      // shots/sec base
    float bulletDamage = 4.0f;
    float distance = 0.0f;
    float time = 0.0f;
    float screenShake = 0.0f;
    float muzzleFlash = 0.0f;
    int score = 0;
    int wave = 1;
    bool gameOver = false;

    std::vector<Gate> gates;
    std::vector<Enemy> enemies;
    std::vector<Barrel> barrels;
    std::vector<Bullet> bullets;
    std::vector<Particle> particles;

    // Deterministic spiral formation offset for squad member i
    static Vec2 squadOffset(int index);

private:
    float fireCooldown_ = 0.0f;
    float gateSpawnTimer_ = 0.0f;
    float enemySpawnTimer_ = 0.0f;
    float barrelSpawnTimer_ = 0.0f;
    int nextPairId_ = 1;
    uint32_t rngState_ = 0x12345678u;

    uint32_t randU32();
    float randFloat(float minVal, float maxVal);
    int randInt(int minVal, int maxVal);

    void spawnGatePair();
    void spawnEnemyWave();
    void spawnBarrel();
    void fireSquadBullets();
    void applyGateEffect(GateOp op, int value);
    void spawnBurst(float x, float y, float z, const Vec4& color, int count);
};
