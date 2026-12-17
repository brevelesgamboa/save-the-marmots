#pragma once

#include <cstddef>
#include <functional>
#include <vector>
#include <glm/glm.hpp>

#include "BoidSystem.h"
#include "Collision.h"

struct LeaderLaserState
{
    float cooldown = 2.0f;
    float chargeTimer = 0.0f;
    float holdAimTimer = 0.0f;
    glm::vec3 aimDir{0.0f, 0.0f, 1.0f};
};

struct LaserBolt
{
    glm::vec3 originXZ{0.0f};
    glm::vec3 dirXZ{0.0f, 0.0f, 1.0f};
    float eyeY = 1.95f;
    float yaw = 0.0f;
    float distanceTraveled = 0.0f;
};

struct LaserRenderData
{
    glm::vec3 center{0.0f};
    glm::vec3 scale{1.0f};
    float yaw = 0.0f;
    float pitch = 0.0f;
    bool warning = false;
};

class LaserSystem
{
public:
    using SurfaceHeight = std::function<float(float, float)>;

    void reset(std::size_t groupCount);
    void update(float deltaTime,
                const std::vector<BoidSystem> &flocks,
                const glm::vec3 &targetPos,
                bool canFire,
                const CollisionSystem &collision,
                const SurfaceHeight &surfaceHeight,
                bool collisionEnabled);

    // Check if any active laser bolt intersects the car; despawns the hitting bolt.
    bool consumeCarHit(const OrientedBox &carBounds,
                       const SurfaceHeight &surfaceHeight,
                       glm::vec3 &hitPos);
    bool consumeShotFired();

    bool isLeaderCharging(std::size_t groupIndex) const;
    bool hasTelegraph(std::size_t groupIndex) const;
    bool getLeaderAimYaw(std::size_t groupIndex, float &outYaw) const;

    std::vector<LaserRenderData> collectRenderables(const std::vector<BoidSystem> &flocks,
                                                    const SurfaceHeight &surfaceHeight) const;

    const std::vector<LaserBolt> &getBolts() const { return bolts; }

private:
    std::vector<LeaderLaserState> leaders;
    std::vector<LaserBolt> bolts;
    bool shotFiredFlag = false;

    float boltHeightAt(const LaserBolt &bolt, float dist, const SurfaceHeight &surfaceHeight) const;
    OrientedBox boltBounds(const LaserBolt &bolt, const SurfaceHeight &surfaceHeight) const;
    LaserRenderData boltRenderable(const LaserBolt &bolt, const SurfaceHeight &surfaceHeight) const;
};
