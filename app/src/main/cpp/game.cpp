#include "game.h"

#include <algorithm>
#include <cmath>

std::string Gate::label() const {
    switch (op) {
        case GateOp::ADD_SQUAD: return "+" + std::to_string(value);
        case GateOp::MUL_SQUAD: return "x" + std::to_string(value);
        case GateOp::SUB_SQUAD: return "-" + std::to_string(value);
        case GateOp::DIV_SQUAD: return "/" + std::to_string(value);
        case GateOp::FIRE_RATE: return "FIRE+";
        case GateOp::DAMAGE:    return "DMG+";
    }
    return "+1";
}

Game::Game() {
    reset();
}

void Game::reset() {
    playerX = 0.0f;
    targetX = 0.0f;
    squadCount = 5;
    fireRate = 4.5f;
    bulletDamage = 4.0f;
    distance = 0.0f;
    time = 0.0f;
    screenShake = 0.0f;
    muzzleFlash = 0.0f;
    score = 0;
    wave = 1;
    gameOver = false;

    fireCooldown_ = 0.0f;
    gateSpawnTimer_ = 1.0f;
    enemySpawnTimer_ = 2.0f;
    barrelSpawnTimer_ = 4.5f;
    nextPairId_ = 1;

    gates.clear();
    enemies.clear();
    barrels.clear();
    bullets.clear();
    particles.clear();
}

uint32_t Game::randU32() {
    uint32_t x = rngState_;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState_ = x;
    return x;
}

float Game::randFloat(float minVal, float maxVal) {
    float t = static_cast<float>(randU32() & 0xFFFFu) / 65535.0f;
    return minVal + t * (maxVal - minVal);
}

int Game::randInt(int minVal, int maxVal) {
    if (maxVal <= minVal) return minVal;
    return minVal + static_cast<int>(randU32() % static_cast<uint32_t>(maxVal - minVal + 1));
}

Vec2 Game::squadOffset(int index) {
    if (index == 0) return {0.0f, 0.0f};
    constexpr float goldenAngle = 2.39996323f;
    float r = 0.42f * std::sqrt(static_cast<float>(index));
    float theta = static_cast<float>(index) * goldenAngle;
    return {std::cos(theta) * r, std::sin(theta) * r * 0.85f};
}

void Game::onDragDelta(float normalizedDeltaX) {
    if (gameOver) return;
    targetX += normalizedDeltaX * (TRACK_HALF_WIDTH * 2.4f);
    float maxX = TRACK_HALF_WIDTH - 0.75f;
    targetX = std::clamp(targetX, -maxX, maxX);
}

void Game::onTap() {
    if (gameOver) {
        reset();
    }
}

void Game::spawnBurst(float x, float y, float z, const Vec4& color, int count) {
    for (int i = 0; i < count; ++i) {
        Particle p;
        p.x = x;
        p.y = y;
        p.z = z;
        p.vx = randFloat(-3.5f, 3.5f);
        p.vy = randFloat(2.0f, 6.0f);
        p.vz = randFloat(-3.5f, 3.5f);
        p.maxLife = randFloat(0.25f, 0.55f);
        p.life = p.maxLife;
        p.size = randFloat(0.10f, 0.22f);
        p.color = color;
        particles.push_back(p);
    }
}

void Game::applyGateEffect(GateOp op, int value) {
    switch (op) {
        case GateOp::ADD_SQUAD:
            squadCount += value;
            break;
        case GateOp::MUL_SQUAD:
            squadCount *= value;
            break;
        case GateOp::SUB_SQUAD:
            squadCount -= value;
            break;
        case GateOp::DIV_SQUAD:
            squadCount = std::max(0, squadCount / std::max(1, value));
            break;
        case GateOp::FIRE_RATE:
            fireRate = std::min(16.0f, fireRate + 1.25f);
            break;
        case GateOp::DAMAGE:
            bulletDamage += 2.0f;
            break;
    }
    squadCount = std::clamp(squadCount, 0, 250);
    if (squadCount <= 0) {
        gameOver = true;
    }
}

void Game::spawnGatePair() {
    int pairId = nextPairId_++;
    float spawnZ = -58.0f;

    auto makeGoodGate = [&](float x) {
        Gate g;
        g.x = x;
        g.z = spawnZ;
        g.pairId = pairId;
        g.isGood = true;
        int roll = randInt(0, 9);
        if (roll <= 3) {
            g.op = GateOp::ADD_SQUAD;
            g.value = randInt(3, 8 + wave);
        } else if (roll <= 5) {
            g.op = GateOp::MUL_SQUAD;
            g.value = 2;
        } else if (roll <= 7) {
            g.op = GateOp::FIRE_RATE;
            g.value = 1;
        } else {
            g.op = GateOp::DAMAGE;
            g.value = 1;
        }
        return g;
    };

    auto makeBadGate = [&](float x) {
        Gate g;
        g.x = x;
        g.z = spawnZ;
        g.pairId = pairId;
        g.isGood = false;
        if (randInt(0, 2) == 0) {
            g.op = GateOp::DIV_SQUAD;
            g.value = 2;
        } else {
            g.op = GateOp::SUB_SQUAD;
            g.value = randInt(3, 6 + wave);
        }
        return g;
    };

    bool leftGood = (randInt(0, 1) == 0);
    if (leftGood) {
        gates.push_back(makeGoodGate(-2.05f));
        gates.push_back(randInt(0, 3) == 0 ? makeGoodGate(2.05f) : makeBadGate(2.05f));
    } else {
        gates.push_back(randInt(0, 3) == 0 ? makeGoodGate(-2.05f) : makeBadGate(-2.05f));
        gates.push_back(makeGoodGate(2.05f));
    }
}

void Game::spawnEnemyWave() {
    bool bossWave = (wave % 3 == 0);
    int count = bossWave ? 1 : std::min(18, 4 + wave * 2);

    if (bossWave) {
        Enemy b;
        b.x = randFloat(-1.8f, 1.8f);
        b.z = -62.0f;
        b.radius = 1.05f;
        b.maxHp = 80.0f + wave * 45.0f;
        b.hp = b.maxHp;
        b.speed = 2.0f;
        b.isBoss = true;
        enemies.push_back(b);
    } else {
        float centerX = randFloat(-1.8f, 1.8f);
        for (int i = 0; i < count; ++i) {
            Enemy e;
            e.x = std::clamp(centerX + randFloat(-1.9f, 1.9f), -TRACK_HALF_WIDTH + 0.6f, TRACK_HALF_WIDTH - 0.6f);
            e.z = -56.0f - randFloat(0.0f, 6.5f);
            e.radius = 0.45f;
            e.maxHp = 8.0f + wave * 3.5f;
            e.hp = e.maxHp;
            e.speed = 2.8f + std::min(3.5f, wave * 0.25f);
            enemies.push_back(e);
        }
    }
    wave++;
}

void Game::spawnBarrel() {
    Barrel br;
    br.x = randFloat(-TRACK_HALF_WIDTH + 1.0f, TRACK_HALF_WIDTH - 1.0f);
    br.z = -54.0f;
    br.maxHp = 18.0f + wave * 8.0f;
    br.hp = br.maxHp;
    br.rewardOp = (randInt(0, 1) == 0) ? GateOp::ADD_SQUAD : GateOp::DAMAGE;
    br.rewardValue = randInt(3, 6);
    barrels.push_back(br);
}

void Game::fireSquadBullets() {
    int streams = std::min(squadCount, 12);
    float dmgScale = static_cast<float>(squadCount) / static_cast<float>(std::max(1, streams));

    muzzleFlash = 1.0f;
    for (int i = 0; i < streams; ++i) {
        Vec2 off = squadOffset(i);
        Bullet b;
        b.x = playerX + off.x;
        b.y = 0.65f;
        b.z = off.y - 0.55f;
        b.vz = -38.0f;
        b.damage = bulletDamage * dmgScale;
        bullets.push_back(b);
    }
}

void Game::update(float dt) {
    dt = std::min(dt, 0.05f);
    time += dt;
    screenShake = std::max(0.0f, screenShake - dt * 3.8f);
    muzzleFlash = std::max(0.0f, muzzleFlash - dt * 14.0f);

    // Update particles even on game over
    for (auto& p : particles) {
        p.x += p.vx * dt;
        p.y += p.vy * dt;
        p.z += p.vz * dt;
        p.vy -= 14.0f * dt;
        p.life -= dt;
    }
    particles.erase(
        std::remove_if(particles.begin(), particles.end(), [](const Particle& p) { return p.life <= 0.0f; }),
        particles.end());

    if (gameOver) return;

    // Smooth steering
    playerX += (targetX - playerX) * std::min(1.0f, dt * 16.0f);
    distance += TRACK_SPEED * dt;

    // Spawners
    gateSpawnTimer_ -= dt;
    if (gateSpawnTimer_ <= 0.0f) {
        spawnGatePair();
        gateSpawnTimer_ = 3.4f;
    }

    enemySpawnTimer_ -= dt;
    if (enemySpawnTimer_ <= 0.0f) {
        spawnEnemyWave();
        enemySpawnTimer_ = 4.2f;
    }

    barrelSpawnTimer_ -= dt;
    if (barrelSpawnTimer_ <= 0.0f) {
        spawnBarrel();
        barrelSpawnTimer_ = 5.5f;
    }

    // Auto-fire
    fireCooldown_ -= dt;
    if (fireCooldown_ <= 0.0f && squadCount > 0) {
        fireSquadBullets();
        fireCooldown_ = 1.0f / fireRate;
    }

    // Move bullets
    for (auto& b : bullets) {
        if (!b.alive) continue;
        b.z += b.vz * dt;
        if (b.z < -68.0f) b.alive = false;
    }

    // Move & check gates
    for (auto& g : gates) {
        g.z += TRACK_SPEED * dt;
        if (!g.triggered && g.z >= -0.4f && g.z <= 0.9f) {
            if (std::abs(playerX - g.x) <= g.halfWidth) {
                int pid = g.pairId;
                for (auto& other : gates) {
                    if (other.pairId == pid) other.triggered = true;
                }
                applyGateEffect(g.op, g.value);
                Vec4 burstCol = g.isGood ? Vec4{0.2f, 0.75f, 1.0f, 1.0f} : Vec4{1.0f, 0.25f, 0.25f, 1.0f};
                spawnBurst(playerX, 1.0f, 0.0f, burstCol, 14);
                screenShake = std::max(screenShake, g.isGood ? 0.22f : 0.45f);
            }
        }
    }

    // Move & check barrels
    for (auto& br : barrels) {
        if (!br.alive) continue;
        br.z += TRACK_SPEED * dt;
        br.hitFlash = std::max(0.0f, br.hitFlash - dt * 6.0f);

        for (auto& b : bullets) {
            if (!b.alive) continue;
            float dx = b.x - br.x;
            float dz = b.z - br.z;
            if (dx * dx + dz * dz <= (br.radius + 0.25f) * (br.radius + 0.25f)) {
                b.alive = false;
                br.hp -= b.damage;
                br.hitFlash = 1.0f;
                if (br.hp <= 0.0f) {
                    br.alive = false;
                    score += 25;
                    applyGateEffect(br.rewardOp, br.rewardValue);
                    spawnBurst(br.x, 0.8f, br.z, {1.0f, 0.75f, 0.2f, 1.0f}, 16);
                    screenShake = std::max(screenShake, 0.35f);
                    break;
                }
            }
        }

        if (br.alive && br.z > 4.0f) br.alive = false;
    }

    // Move & check enemies
    for (auto& e : enemies) {
        if (!e.alive) continue;
        e.z += (TRACK_SPEED + e.speed) * dt;
        e.hitFlash = std::max(0.0f, e.hitFlash - dt * 6.0f);

        // Gently steer toward player when close
        if (e.z > -16.0f) {
            float dx = playerX - e.x;
            e.x += std::clamp(dx, -2.5f, 2.5f) * dt;
        }

        // Bullet hits
        for (auto& b : bullets) {
            if (!b.alive) continue;
            float dx = b.x - e.x;
            float dz = b.z - e.z;
            float hitR = e.radius + 0.22f;
            if (dx * dx + dz * dz <= hitR * hitR) {
                b.alive = false;
                e.hp -= b.damage;
                e.hitFlash = 1.0f;
                if (e.hp <= 0.0f) {
                    e.alive = false;
                    score += e.isBoss ? 150 : 10;
                    spawnBurst(e.x, 0.8f, e.z, {1.0f, 0.28f, 0.28f, 1.0f}, e.isBoss ? 26 : 9);
                    if (e.isBoss) screenShake = std::max(screenShake, 0.65f);
                    break;
                }
            }
        }

        // Enemy reaches squad
        if (e.alive && e.z >= -0.8f && e.z <= 1.2f) {
            float squadRadius = 0.65f + std::min(1.3f, std::sqrt(static_cast<float>(squadCount)) * 0.22f);
            if (std::abs(e.x - playerX) <= squadRadius + e.radius) {
                e.alive = false;
                int loss = e.isBoss ? std::max(5, squadCount / 2) : 1;
                squadCount = std::max(0, squadCount - loss);
                spawnBurst(e.x, 0.7f, 0.0f, {0.2f, 0.65f, 1.0f, 1.0f}, 10);
                screenShake = std::max(screenShake, e.isBoss ? 0.75f : 0.30f);
                if (squadCount <= 0) {
                    gameOver = true;
                }
            }
        }

        if (e.alive && e.z > 5.0f) e.alive = false;
    }

    // Cleanup dead/off-screen entities
    gates.erase(std::remove_if(gates.begin(), gates.end(),
                               [](const Gate& g) { return g.z > 5.0f; }),
                gates.end());
    enemies.erase(std::remove_if(enemies.begin(), enemies.end(),
                                 [](const Enemy& e) { return !e.alive; }),
                  enemies.end());
    barrels.erase(std::remove_if(barrels.begin(), barrels.end(),
                                 [](const Barrel& br) { return !br.alive; }),
                  barrels.end());
    bullets.erase(std::remove_if(bullets.begin(), bullets.end(),
                                 [](const Bullet& b) { return !b.alive; }),
                  bullets.end());
}
