#include "MeteorSystem.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr float maxMeteorBound = 495.0f;
constexpr float maxMeteorAge = 7.0f;
constexpr float oobStrikeInterval = 0.45f;
constexpr float slowCarSpeedThreshold = 12.0f;
constexpr float slowCarStrikeInterval = 0.85f;
constexpr float fastCarStrikeInterval = 2.60f;
}

float MeteorSystem::randRange(float lo, float hi)
{
    return std::uniform_real_distribution<float>(lo, hi)(rng);
}

void MeteorSystem::reset(std::uint32_t seed)
{
    meteors.clear();
    rng.seed(seed);
    nextId = 1;
    elapsedTime = 0.0f;
    spawnTimer = 0.35f;
    oobTimer = 0.0f;
    finalTenStrikeTimer = 0.75f;

    // Seed initial meteors well above hills and outer areas so they are visible right away.
    for (int i = 0; i < 6; ++i) {
        spawnMapMeteor(false);
        meteors.back().position.y = randRange(36.0f, 76.0f);
    }
}

void MeteorSystem::spawnMapMeteor(bool finalTen)
{
    // Open lunar hill regions and outer horizon rings outside the two city districts.
    struct ZoneBox {
        glm::vec2 minXZ;
        glm::vec2 maxXZ;
    };
    const ZoneBox emptyZones[] = {
        {{65.0f, -305.0f},  {305.0f, -35.0f}},   // 0: NE open hills & NE rocket corner
        {{-305.0f, 15.0f},  {-95.0f, 305.0f}},   // 1: SW open hills & SW rocket corner
        {{-90.0f, 155.0f},  {10.0f, 305.0f}},    // 2: South-Central open hills
        {{25.0f, -305.0f},  {165.0f, -135.0f}},  // 3: North-Central open hills
        {{265.0f, -400.0f}, {410.0f, 400.0f}},   // 4: Outer East lunar hills
        {{-410.0f, -400.0f},{-265.0f, 400.0f}},  // 5: Outer West lunar hills
        {{-400.0f, -410.0f},{400.0f, -280.0f}},  // 6: Outer North lunar hills
        {{-400.0f, 280.0f}, {400.0f, 410.0f}},   // 7: Outer South lunar hills
        // Final 10 marmots also rain meteors directly over the regular city/hub map:
        {{-235.0f, -260.0f},{5.0f, -45.0f}},     // 8: District 1 city & factory
        {{35.0f, 10.0f},    {245.0f, 245.0f}},   // 9: District 2 city & factory
        {{-90.0f, -35.0f},  {20.0f, 145.0f}}     // 10: Central hub corridor
    };

    int zoneIdx = 0;
    if (finalTen) {
        // Spread extra spawns directly across regular map zones (8..10) plus empty zones (0..7).
        int roll = std::uniform_int_distribution<int>(0, 12)(rng);
        zoneIdx = (roll < 5) ? (8 + (roll % 3)) : (roll - 5);
    } else {
        int roll = std::uniform_int_distribution<int>(0, 9)(rng);
        zoneIdx = roll < 6 ? (roll % 4) : (4 + (roll - 6));
    }
    const ZoneBox &z = emptyZones[zoneIdx];

    glm::vec2 aimXZ(randRange(z.minXZ.x, z.maxXZ.x), randRange(z.minXZ.y, z.maxXZ.y));
    float angle = randRange(0.0f, 6.2831853f);
    glm::vec2 dirXZ(std::cos(angle), std::sin(angle));
    glm::vec2 startXZ = aimXZ - dirXZ * randRange(25.0f, 48.0f);

    Meteor m;
    m.id = nextId++;
    m.position = glm::vec3(startXZ.x, randRange(68.0f, 84.0f), startXZ.y);
    float horizSpeed = randRange(16.0f, 24.0f);
    m.velocity = glm::vec3(dirXZ.x * horizSpeed, -randRange(27.0f, 35.0f), dirXZ.y * horizSpeed);
    m.radius = randRange(2.5f, 3.4f);
    m.outOfBoundsStrike = false;
    meteors.push_back(m);
}

void MeteorSystem::spawnTargetedMeteor(const glm::vec3 &carPos, const glm::vec3 &carVel,
                                         const SurfaceHeight &surfaceHeight,
                                         bool isOobStrike, float leadTime,
                                         float flightTime, float startSpread, float aimJitter)
{
    glm::vec2 jitter(aimJitter > 0.0f ? randRange(-aimJitter, aimJitter) : 0.0f,
                     aimJitter > 0.0f ? randRange(-aimJitter, aimJitter) : 0.0f);
    glm::vec2 targetXZ(carPos.x + carVel.x * leadTime + jitter.x,
                       carPos.z + carVel.z * leadTime + jitter.y);
    float groundY = surfaceHeight ? surfaceHeight(targetXZ.x, targetXZ.y) : 0.0f;

    glm::vec2 startOffset(randRange(-startSpread, startSpread), randRange(-startSpread, startSpread));
    glm::vec3 startPos(targetXZ.x + startOffset.x, groundY + 40.0f, targetXZ.y + startOffset.y);
    glm::vec3 targetPos(targetXZ.x, groundY + 0.7f, targetXZ.y);

    Meteor m;
    m.id = nextId++;
    m.position = startPos;
    m.velocity = (targetPos - startPos) / flightTime;
    m.radius = isOobStrike ? 2.8f : 3.0f;
    m.outOfBoundsStrike = isOobStrike;
    meteors.push_back(m);
}

void MeteorSystem::update(float deltaTime,
                          const SurfaceHeight &surfaceHeight,
                          std::vector<glm::vec3> &outExplosions,
                          float savedProgress,
                          const glm::vec3 &carPos,
                          const glm::vec3 &carVel,
                          bool carOutOfBounds,
                          bool finalTen,
                          const CollisionSystem *collision,
                          bool fastEscalation)
{
    if (!std::isfinite(deltaTime) || deltaTime <= 0.0f) return;
    float dt = std::min(deltaTime, 0.1f);
    elapsedTime += dt;

    // Gradually escalate meteor frequency across empty areas over time and saved marmots.
    float progress = glm::clamp(savedProgress, 0.0f, 1.0f);
    float intensity = fastEscalation
        ? glm::clamp(0.35f + 0.65f * (elapsedTime / 45.0f) + 0.65f * progress, 0.0f, 1.0f)
        : glm::clamp(0.55f * (elapsedTime / 120.0f) + 0.55f * progress, 0.0f, 1.0f);
    float currentInterval = glm::mix(0.65f, 0.28f, intensity);
    std::size_t currentMax = static_cast<std::size_t>(std::round(glm::mix(10.0f, 18.0f, intensity)));
    if (finalTen) {
        currentInterval = std::min(currentInterval, 0.14f);
        currentMax = std::max<std::size_t>(currentMax, 22);
    }

    spawnTimer -= dt;
    if (spawnTimer <= 0.0f) {
        if (meteors.size() < currentMax) {
            spawnMapMeteor(finalTen);
        }
        spawnTimer = currentInterval;
    }

    if (carOutOfBounds) {
        oobTimer -= dt;
        if (oobTimer <= 0.0f) {
            spawnTargetedMeteor(carPos, carVel, surfaceHeight, true, 1.05f, 1.05f, 18.0f, 0.0f);
            oobTimer = oobStrikeInterval;
        }
        finalTenStrikeTimer = 0.75f;
    } else {
        oobTimer = 0.0f;
        if (finalTen) {
            // In the Final 10, slowing down or stopping quickly draws steep meteors onto the car;
            // keeping speed up drives safely past before the strike lands.
            float horizSpeed = glm::length(glm::vec2(carVel.x, carVel.z));
            float interval = horizSpeed < slowCarSpeedThreshold
                ? slowCarStrikeInterval : fastCarStrikeInterval;
            finalTenStrikeTimer = std::min(finalTenStrikeTimer, interval);
            finalTenStrikeTimer -= dt;
            if (finalTenStrikeTimer <= 0.0f) {
                if (meteors.size() < currentMax) {
                    spawnTargetedMeteor(carPos, carVel, surfaceHeight, false, 0.25f, 1.05f, 3.5f, 1.0f);
                }
                finalTenStrikeTimer = interval;
            }
        } else {
            finalTenStrikeTimer = 0.75f;
        }
    }

    for (auto &m : meteors) {
        m.position += m.velocity * dt;
        m.spin += 2.2f * dt;
        m.age += dt;
    }

    meteors.erase(std::remove_if(meteors.begin(), meteors.end(), [&](const Meteor &m) {
        // Despawn cleanly on purpose if a meteor goes too far or times out.
        if (std::abs(m.position.x) > maxMeteorBound ||
            std::abs(m.position.z) > maxMeteorBound ||
            m.age > maxMeteorAge) {
            return true;
        }
        // Explode on solid buildings, rockets, or static rocks instead of clipping/sticking inside.
        if (collision) {
            const float hitRadius = m.radius * 0.75f;
            for (const AABB &box : collision->staticColliders) {
                if (box.containsPoint(m.position, hitRadius)) {
                    outExplosions.push_back(m.position);
                    return true;
                }
            }
            for (const MeshCollider &rock : collision->meshColliders) {
                if (rock.intersectsSphere(m.position, m.radius * 0.7f)) {
                    outExplosions.push_back(m.position);
                    return true;
                }
            }
        }
        float groundY = surfaceHeight ? surfaceHeight(m.position.x, m.position.z) : 0.0f;
        if (m.position.y <= groundY + m.radius * 0.85f) {
            outExplosions.push_back(glm::vec3(m.position.x, groundY + 0.5f, m.position.z));
            return true;
        }
        return false;
    }), meteors.end());
}

bool MeteorSystem::consumeCarHit(const OrientedBox &carBounds, glm::vec3 &outHitPos, int &outDamage)
{
    for (std::size_t i = 0; i < meteors.size(); ++i) {
        if (carBounds.intersectsCircle(meteors[i].position, meteors[i].radius)) {
            outHitPos = meteors[i].position;
            outDamage = meteors[i].outOfBoundsStrike ? 25 : 10;
            meteors.erase(meteors.begin() + static_cast<std::ptrdiff_t>(i));
            return true;
        }
    }
    return false;
}
