#include "LaserSystem.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr float triggerRange = 85.0f;
constexpr float fireCooldown = 3.6f;
constexpr float chargeDuration = 0.85f;
constexpr float telegraphShowTime = 0.40f;
constexpr float aimLockTime = 0.50f;
constexpr float postShotHoldTime = 0.25f;
constexpr float laserSpeed = 38.0f;
constexpr float laserLength = 14.0f;
constexpr float laserThickness = 0.52f;
constexpr float laserMaxRange = 105.0f;
constexpr float telegraphLength = 38.0f;
constexpr float eyeForwardOffset = 0.50f;
constexpr float eyeVerticalOffset = 1.825f;

glm::vec3 horizontalDir(const glm::vec3 &from, const glm::vec3 &to)
{
    glm::vec3 delta(to.x - from.x, 0.0f, to.z - from.z);
    float lenSq = glm::dot(delta, delta);
    if (lenSq > 0.0001f) return delta / std::sqrt(lenSq);
    return glm::vec3(0.0f, 0.0f, 1.0f);
}
}

void LaserSystem::reset(std::size_t groupCount)
{
    leaders.assign(groupCount, LeaderLaserState{});
    for (std::size_t i = 0; i < leaders.size(); ++i) {
        leaders[i].cooldown = 1.6f + 0.35f * static_cast<float>(i % 6);
    }
    bolts.clear();
    shotFiredFlag = false;
}

float LaserSystem::boltHeightAt(const LaserBolt &bolt, float dist,
                                const SurfaceHeight &surfaceHeight) const
{
    // Interpolate from the tall leader eye height down to car height so the beam stays visible and dodgeable.
    glm::vec3 pos = bolt.originXZ + bolt.dirXZ * dist;
    float groundY = surfaceHeight ? surfaceHeight(pos.x, pos.z) : 0.0f;
    float dropBlend = glm::clamp(dist / laserLength, 0.0f, 1.0f);
    return glm::mix(bolt.eyeY, groundY + 0.85f, dropBlend);
}

OrientedBox LaserSystem::boltBounds(const LaserBolt &bolt,
                                    const SurfaceHeight &surfaceHeight) const
{
    float visibleLen = std::min(laserLength, bolt.distanceTraveled);
    float midDist = std::max(0.0f, bolt.distanceTraveled - 0.5f * visibleLen);
    glm::vec3 centerXZ = bolt.originXZ + bolt.dirXZ * midDist;
    float centerY = boltHeightAt(bolt, midDist, surfaceHeight);
    return OrientedBox(glm::vec3(centerXZ.x, centerY, centerXZ.z),
                       glm::vec3(0.5f * laserThickness, 0.25f, 0.5f * visibleLen),
                       bolt.yaw);
}

LaserRenderData LaserSystem::boltRenderable(const LaserBolt &bolt,
                                            const SurfaceHeight &surfaceHeight) const
{
    float visibleLen = std::min(laserLength, bolt.distanceTraveled);
    float tipDist = bolt.distanceTraveled;
    float tailDist = tipDist - visibleLen;
    float midDist = 0.5f * (tipDist + tailDist);

    glm::vec3 midXZ = bolt.originXZ + bolt.dirXZ * midDist;
    float tipY = boltHeightAt(bolt, tipDist, surfaceHeight);
    float tailY = boltHeightAt(bolt, tailDist, surfaceHeight);
    float centerY = 0.5f * (tipY + tailY);
    float pitch = std::atan2(tailY - tipY, std::max(visibleLen, 0.01f));

    return {glm::vec3(midXZ.x, centerY, midXZ.z),
            glm::vec3(laserThickness, laserThickness, visibleLen),
            bolt.yaw,
            pitch,
            false};
}

void LaserSystem::update(float deltaTime,
                         const std::vector<BoidSystem> &flocks,
                         const glm::vec3 &targetPos,
                         bool canFire,
                         const CollisionSystem &collision,
                         const SurfaceHeight &surfaceHeight,
                         bool collisionEnabled)
{
    if (leaders.size() != flocks.size()) {
        reset(flocks.size());
    }

    for (std::size_t i = 0; i < flocks.size(); ++i) {
        auto &st = leaders[i];
        const auto &boids = flocks[i].getBoids();
        if (boids.empty()) {
            st.chargeTimer = 0.0f;
            st.holdAimTimer = 0.0f;
            continue;
        }

        const Boid &leader = boids.front();
        if (st.holdAimTimer > 0.0f) {
            st.holdAimTimer = std::max(0.0f, st.holdAimTimer - deltaTime);
        }

        if (!canFire) {
            st.chargeTimer = 0.0f;
            continue;
        }

        glm::vec3 toTarget(targetPos.x - leader.position.x, 0.0f,
                           targetPos.z - leader.position.z);
        float distSq = glm::dot(toTarget, toTarget);

        if (st.chargeTimer > 0.0f) {
            st.chargeTimer += deltaTime;
            // Track the target early, then lock aim so moving dodges cleanly.
            if (st.chargeTimer < aimLockTime) {
                st.aimDir = horizontalDir(leader.position, targetPos);
            }
            if (st.chargeTimer >= chargeDuration) {
                glm::vec3 eyeXZ(leader.position.x + st.aimDir.x * eyeForwardOffset,
                                0.0f,
                                leader.position.z + st.aimDir.z * eyeForwardOffset);
                float eyeY = leader.position.y + eyeVerticalOffset;
                bolts.push_back({eyeXZ, st.aimDir, eyeY,
                                 std::atan2(st.aimDir.x, st.aimDir.z), 0.1f});
                shotFiredFlag = true;
                st.chargeTimer = 0.0f;
                st.cooldown = fireCooldown;
                st.holdAimTimer = postShotHoldTime;
            }
        } else {
            if (st.cooldown > 0.0f) {
                st.cooldown = std::max(0.0f, st.cooldown - deltaTime);
            } else if (distSq <= triggerRange * triggerRange) {
                st.aimDir = horizontalDir(leader.position, targetPos);
                st.chargeTimer = 0.001f;
            }
        }
    }

    for (auto &bolt : bolts) {
        bolt.distanceTraveled += laserSpeed * deltaTime;
    }

    bolts.erase(std::remove_if(bolts.begin(), bolts.end(), [&](const LaserBolt &bolt) {
        if (bolt.distanceTraveled > laserMaxRange) return true;
        if (!collisionEnabled) return false;
        glm::vec3 tipXZ = bolt.originXZ + bolt.dirXZ * bolt.distanceTraveled;
        float tipY = boltHeightAt(bolt, bolt.distanceTraveled, surfaceHeight);
        OrientedBox tipBox(glm::vec3(tipXZ.x, tipY, tipXZ.z), glm::vec3(0.20f), 0.0f);
        return collision.blocksVehicle(tipBox, 0.5f);
    }), bolts.end());
}

bool LaserSystem::consumeCarHit(const OrientedBox &carBounds,
                                const SurfaceHeight &surfaceHeight,
                                glm::vec3 &hitPos)
{
    for (std::size_t i = 0; i < bolts.size(); ++i) {
        OrientedBox box = boltBounds(bolts[i], surfaceHeight);
        if (carBounds.intersects(box)) {
            hitPos = 0.5f * (carBounds.center + box.center);
            bolts.erase(bolts.begin() + static_cast<std::ptrdiff_t>(i));
            return true;
        }
    }
    return false;
}

bool LaserSystem::consumeShotFired()
{
    bool fired = shotFiredFlag;
    shotFiredFlag = false;
    return fired;
}

bool LaserSystem::isLeaderCharging(std::size_t groupIndex) const
{
    return groupIndex < leaders.size() && leaders[groupIndex].chargeTimer > 0.0f;
}

bool LaserSystem::hasTelegraph(std::size_t groupIndex) const
{
    return groupIndex < leaders.size() &&
           leaders[groupIndex].chargeTimer >= telegraphShowTime;
}

bool LaserSystem::getLeaderAimYaw(std::size_t groupIndex, float &outYaw) const
{
    if (groupIndex >= leaders.size()) return false;
    const auto &st = leaders[groupIndex];
    if (st.chargeTimer <= 0.0f && st.holdAimTimer <= 0.0f) return false;
    outYaw = std::atan2(st.aimDir.x, st.aimDir.z);
    return true;
}

std::vector<LaserRenderData> LaserSystem::collectRenderables(const std::vector<BoidSystem> &flocks,
                                                           const SurfaceHeight &surfaceHeight) const
{
    std::vector<LaserRenderData> items;
    for (std::size_t i = 0; i < flocks.size() && i < leaders.size(); ++i) {
        const auto &boids = flocks[i].getBoids();
        if (boids.empty() || !hasTelegraph(i)) continue;
        const auto &leader = boids.front();
        const auto &st = leaders[i];
        glm::vec3 eyeXZ(leader.position.x + st.aimDir.x * eyeForwardOffset,
                        0.0f,
                        leader.position.z + st.aimDir.z * eyeForwardOffset);
        float eyeY = leader.position.y + eyeVerticalOffset;
        glm::vec3 farXZ = eyeXZ + st.aimDir * telegraphLength;
        float farGround = surfaceHeight ? surfaceHeight(farXZ.x, farXZ.z) : 0.0f;
        float farY = farGround + 0.85f;
        glm::vec3 midXZ = eyeXZ + st.aimDir * (0.5f * telegraphLength);
        float centerY = 0.5f * (eyeY + farY);
        float pitch = std::atan2(eyeY - farY, telegraphLength);

        items.push_back({glm::vec3(midXZ.x, centerY, midXZ.z),
                         glm::vec3(0.08f, 0.08f, telegraphLength),
                         std::atan2(st.aimDir.x, st.aimDir.z),
                         pitch,
                         true});
    }

    for (const auto &bolt : bolts) {
        items.push_back(boltRenderable(bolt, surfaceHeight));
    }
    return items;
}
