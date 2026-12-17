#pragma once

#include <cstdint>
#include <functional>
#include <random>
#include <vector>
#include <glm/glm.hpp>

#include "Collision.h"

struct Meteor
{
    std::uint64_t id = 0;
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};
    float radius = 2.6f;
    float spin = 0.0f;
    float age = 0.0f;
    bool outOfBoundsStrike = false;
};

class MeteorSystem
{
public:
    using SurfaceHeight = std::function<float(float, float)>;

    void reset(std::uint32_t seed = 4710u);
    void update(float deltaTime,
                const SurfaceHeight &surfaceHeight,
                std::vector<glm::vec3> &outExplosions,
                float savedProgress = 0.0f,
                const glm::vec3 &carPos = glm::vec3(0.0f),
                const glm::vec3 &carVel = glm::vec3(0.0f),
                bool carOutOfBounds = false,
                bool finalTen = false,
                const CollisionSystem *collision = nullptr,
                bool fastEscalation = false);
    bool consumeCarHit(const OrientedBox &carBounds, glm::vec3 &outHitPos, int &outDamage);

    const std::vector<Meteor> &getMeteors() const { return meteors; }

private:
    std::vector<Meteor> meteors;
    std::mt19937 rng{4710u};
    std::uint64_t nextId = 1;
    float elapsedTime = 0.0f;
    float spawnTimer = 0.7f;
    float oobTimer = 0.0f;
    float finalTenStrikeTimer = 0.0f;

    float randRange(float lo, float hi);
    void spawnMapMeteor(bool finalTen);
    void spawnTargetedMeteor(const glm::vec3 &carPos, const glm::vec3 &carVel,
                             const SurfaceHeight &surfaceHeight,
                             bool isOobStrike, float leadTime,
                             float flightTime, float startSpread, float aimJitter);
};
