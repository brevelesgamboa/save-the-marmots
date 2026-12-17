#pragma once

#include <functional>
#include <glm/glm.hpp>

#include "Collision.h"

struct CarInput
{
    float throttle = 0.0f;
    float steering = 0.0f;
    bool boost = false;
    bool handbrake = false;
    bool jump = false;
};

// Driving simulation is independent of GLFW and rendering.
class CarController
{
public:
    using SurfaceHeight = std::function<float(const glm::vec3 &)>;

    void setLocalBounds(const AABB &bounds);
    void reset(const glm::vec3 &position = glm::vec3(0.0f, 0.4f, 35.0f), float yaw = 0.0f);
    void stop();
    void applyObstacleImpact(const glm::vec3 &obstaclePosition);
    void collideWithMover(const glm::vec3 &obstaclePosition,
                          const CollisionSystem &collision,
                          const SurfaceHeight &surfaceHeight,
                          bool collisionEnabled = true);
    void applyBoostPad();
    void addBoost(float amount);
    void update(float deltaTime, const CarInput &input, const CollisionSystem &collision,
                const SurfaceHeight &surfaceHeight, bool collisionEnabled = true);

    const glm::vec3 &getPosition() const { return position; }
    float getYaw() const { return yaw; }
    float getSpeed() const { return glm::dot(velocity, forward()); }
    const glm::vec3 &getVelocity() const { return velocity; }
    float getGroundOffset() const { return groundOffset; }
    bool isBoosting() const { return boosting; }
    bool isDrifting() const { return drifting; }
    bool isGrounded() const { return grounded; }
    float getVerticalVelocity() const { return verticalVelocity; }
    float getBoost() const { return boostFuel; }
    bool isBoostExhausted() const { return boostExhausted; }
    bool consumeImpact();
    bool consumeJump();
    glm::vec3 forward() const;
    OrientedBox boundsAt(const glm::vec3 &position, float yaw) const;

private:
    AABB localBounds{glm::vec3(-0.85f, 0.0f, -2.0f), glm::vec3(0.85f, 1.4f, 2.0f)};
    glm::vec3 position{0.0f, 0.4f, 35.0f};
    float groundOffset = 0.0f;
    float yaw = 0.0f;
    glm::vec3 velocity{0.0f};
    float steering = 0.0f;
    bool boosting = false;
    bool drifting = false;
    bool impactOccurred = false;
    bool jumpOccurred = false;
    bool grounded = true;
    float verticalVelocity = 0.0f;
    float smoothClimbVy = 0.0f;
    float climbTime = 0.0f;
    float coyoteTimer = 0.0f;
    float crashBounceCooldown = 0.0f;
    float padBoostTimer = 0.0f;
    float boostFuel = 100.0f;
    bool boostExhausted = false;

    void stepSubstep(float h, float throttle, const CarInput &input,
                     const CollisionSystem &collision,
                     const SurfaceHeight &surfaceHeight, bool collisionEnabled);
    glm::vec3 stepVerticalMotion(float h, const glm::vec3 &nextXZ, float nextGround);
    void resolveBlockedMove(float h, const glm::vec3 &next, float hereGround,
                            bool wasGrounded, const CollisionSystem &collision,
                            const SurfaceHeight &surfaceHeight);
};
