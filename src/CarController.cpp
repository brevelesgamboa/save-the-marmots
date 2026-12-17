#include "CarController.h"

#include <algorithm>
#include <cmath>

namespace
{
constexpr float pi = 3.14159265359f;
constexpr float forwardSpeed = 28.0f;
constexpr float boostSpeed = 64.0f;
constexpr float reverseSpeed = 20.0f;
constexpr float acceleration = 40.0f;
constexpr float boostAcceleration = 100.0f;
constexpr float reverseAcceleration = 90.0f;
constexpr float boostMax = 100.0f;
constexpr float boostDrainRate = 40.0f;
constexpr float boostRechargeRate = 10.0f;
constexpr float boostResumeThreshold = 25.0f;
constexpr float gravity = 25.0f;
constexpr float fallGravity = 40.0f;
constexpr float jumpSpeed = 16.5f;
constexpr float braking = 50.0f;
constexpr float coastDeceleration = 8.0f;
constexpr float steeringResponse = 18.0f;
constexpr float normalGrip = 14.0f;
constexpr float driftGrip = 0.7f;
constexpr float handbrakeDrag = 3.0f;

float approach(float current, float target, float amount)
{
    if (current < target) return std::min(current + amount, target);
    return std::max(current - amount, target);
}

void escapePenetration(glm::vec3 &position, float yaw, const CollisionSystem &collision,
                       const CarController::SurfaceHeight &surfaceHeight,
                       const std::function<OrientedBox(const glm::vec3 &, float)> &boundsAt)
{
    const float lifts[] = {0.25f, 0.5f, 1.0f, 1.5f, 2.0f};
    for (float lift : lifts) {
        glm::vec3 candidate = position + glm::vec3(0.0f, lift, 0.0f);
        if (!collision.blocksVehicle(boundsAt(candidate, yaw))) {
            position = candidate;
            return;
        }
    }
    const float nudges[] = {0.25f, 0.5f, 1.0f};
    const glm::vec2 dirs[] = {{1.0f, 0.0f}, {-1.0f, 0.0f}, {0.0f, 1.0f}, {0.0f, -1.0f}};
    for (float d : nudges) {
        for (const auto &dir : dirs) {
            glm::vec3 candidate = position + glm::vec3(dir.x * d, 0.0f, dir.y * d);
            candidate.y = std::max(candidate.y, surfaceHeight(candidate));
            if (!collision.blocksVehicle(boundsAt(candidate, yaw))) {
                position = candidate;
                return;
            }
        }
    }
}
}

void CarController::setLocalBounds(const AABB &bounds)
{
    localBounds = bounds;
    groundOffset = -bounds.min.y;
}

void CarController::reset(const glm::vec3 &newPosition, float newYaw)
{
    position = newPosition;
    yaw = newYaw;
    boostFuel = boostMax;
    boostExhausted = false;
    grounded = true;
    verticalVelocity = 0.0f;
    smoothClimbVy = 0.0f;
    climbTime = 0.0f;
    coyoteTimer = 0.0f;
    crashBounceCooldown = 0.0f;
    padBoostTimer = 0.0f;
    stop();
}

void CarController::stop()
{
    velocity = glm::vec3(0.0f);
    steering = 0.0f;
    boosting = false;
    drifting = false;
    impactOccurred = false;
    jumpOccurred = false;
}

void CarController::applyObstacleImpact(const glm::vec3 &obstaclePosition)
{
    glm::vec3 away(position.x - obstaclePosition.x, 0.0f, position.z - obstaclePosition.z);
    float distSq = glm::dot(away, away);
    float impactSpeed = glm::length(velocity);
    if (distSq > 0.0001f) {
        away /= std::sqrt(distSq);
        float inward = glm::dot(velocity, away);
        if (inward < 0.0f) {
            velocity -= inward * away;
        }
        velocity *= 0.5f;
    } else {
        velocity = glm::vec3(0.0f);
    }
    if (crashBounceCooldown <= 0.0f && impactSpeed > 3.0f) {
        verticalVelocity = std::max(verticalVelocity, glm::clamp(impactSpeed * 0.22f, 4.0f, 6.0f));
        grounded = false;
        crashBounceCooldown = 0.45f;
    }
    boosting = false;
    drifting = false;
    padBoostTimer = 0.0f;
}

void CarController::collideWithMover(const glm::vec3 &obstaclePosition,
                                     const CollisionSystem &collision,
                                     const SurfaceHeight &surfaceHeight,
                                     bool collisionEnabled)
{
    applyObstacleImpact(obstaclePosition);
    glm::vec3 away(position.x - obstaclePosition.x, 0.0f, position.z - obstaclePosition.z);
    float distSq = glm::dot(away, away);
    if (distSq > 0.0001f) {
        away /= std::sqrt(distSq);
        glm::vec3 nudged = position + away * 0.25f;
        nudged.y = std::max(position.y, surfaceHeight(nudged));
        if (!collisionEnabled || !collision.blocksVehicle(boundsAt(nudged, yaw))) {
            position = nudged;
        }
    }
}

void CarController::addBoost(float amount)
{
    if (amount <= 0.0f) return;
    boostFuel = std::min(boostMax, boostFuel + amount);
    if (boostFuel >= boostResumeThreshold) {
        boostExhausted = false;
    }
}

void CarController::applyBoostPad()
{
    addBoost(60.0f);
    boostExhausted = false;
    padBoostTimer = 0.85f;
    glm::vec3 fwd = forward();
    float curForward = glm::dot(velocity, fwd);
    if (curForward < boostSpeed) {
        velocity += fwd * (boostSpeed - curForward);
    }
    boosting = true;
}

bool CarController::consumeImpact()
{
    bool hit = impactOccurred;
    impactOccurred = false;
    return hit;
}

bool CarController::consumeJump()
{
    bool jumped = jumpOccurred;
    jumpOccurred = false;
    return jumped;
}

glm::vec3 CarController::forward() const
{
    // The exported car faces -Z at zero yaw.
    return glm::vec3(-std::sin(yaw), 0.0f, -std::cos(yaw));
}

OrientedBox CarController::boundsAt(const glm::vec3 &at, float heading) const
{
    return OrientedBox::fromLocalBounds(localBounds, at + glm::vec3(0, groundOffset, 0), heading);
}

glm::vec3 CarController::stepVerticalMotion(float h, const glm::vec3 &nextXZ, float nextGround)
{
    glm::vec3 next = nextXZ;
    auto advanceAirborne = [&](float initialVy) {
        float g = initialVy < 0.0f ? fallGravity : gravity;
        verticalVelocity = initialVy - g * h;
        next.y = position.y + verticalVelocity * h;
        if (next.y <= nextGround) {
            next.y = nextGround;
            verticalVelocity = 0.0f;
            grounded = true;
        }
    };

    if (!grounded) {
        advanceAirborne(verticalVelocity);
        return next;
    }

    float horizStep = glm::length(glm::vec2(next.x - position.x, next.z - position.z));
    float groundDelta = nextGround - position.y;
    if (horizStep > 0.0001f && groundDelta > 0.0f && groundDelta <= horizStep * 0.85f) {
        // Track climb rate so cresting a hill launches into low-gravity airtime.
        climbTime += h;
        smoothClimbVy += (groundDelta / h - smoothClimbVy) * (1.0f - std::exp(-25.0f * h));
        next.y = nextGround;
        verticalVelocity = 0.0f;
        return next;
    }

    // Driving over a hill crest: if we were climbing uphill (prevClimbVy > 2.5) and the ground starts
    // dropping away, launch into airtime with that upward speed instead of gluing the car to the slope.
    float prevClimbTime = climbTime;
    float prevClimbVy = smoothClimbVy;
    climbTime = 0.0f;
    smoothClimbVy = 0.0f;
    if (groundDelta <= 0.0f && prevClimbTime >= 0.04f && prevClimbVy > 2.5f) {
        grounded = false;
        advanceAirborne(std::min(prevClimbVy, 11.0f));
    } else if (groundDelta < -horizStep * 0.30f - 0.015f) {
        grounded = false;
        advanceAirborne(0.0f);
    } else {
        next.y = nextGround;
        verticalVelocity = 0.0f;
    }
    return next;
}

void CarController::resolveBlockedMove(float h, const glm::vec3 &next, float hereGround,
                                       bool wasGrounded, const CollisionSystem &collision,
                                       const SurfaceHeight &surfaceHeight)
{
    float speedLen = glm::length(velocity);
    glm::vec3 horizOnly(next.x, position.y, next.z);
    glm::vec3 stepOver = next + glm::vec3(0.0f, 0.35f, 0.0f);

    if (next.y < position.y && !collision.blocksVehicle(boundsAt(horizOnly, yaw))) {
        // Landed on top of a mesh obstacle (e.g., rock): stay clear vertically and allow driving off.
        position.x = horizOnly.x;
        position.z = horizOnly.z;
        if (verticalVelocity < -5.5f && crashBounceCooldown <= 0.0f) {
            verticalVelocity = std::min(-verticalVelocity * 0.5f, 7.0f);
            grounded = false;
            crashBounceCooldown = 0.45f;
        } else {
            verticalVelocity = 0.0f;
            grounded = true;
        }
        boosting = false;
        return;
    }

    if (wasGrounded && position.y > hereGround + 0.1f && verticalVelocity <= 0.0f &&
        !collision.blocksVehicle(boundsAt(stepOver, yaw))) {
        position = stepOver;
        grounded = true;
        verticalVelocity = 0.0f;
        boosting = false;
        return;
    }

    if (speedLen > 2.0f) impactOccurred = true;
    if (crashBounceCooldown <= 0.0f && speedLen > 4.0f &&
        (wasGrounded || position.y - hereGround <= 0.6f)) {
        verticalVelocity = std::max(verticalVelocity, glm::clamp(speedLen * 0.22f, 3.8f, 6.0f));
        grounded = false;
        crashBounceCooldown = 0.45f;
    }

    // Slide along clear X or Z axes without letting downward motion clip into walls.
    float slideY = std::max(position.y, next.y);
    glm::vec3 moved(0.0f);
    for (int axis : {0, 2}) {
        glm::vec3 slide = position;
        slide[axis] = next[axis];
        slide.y = std::max(slideY, surfaceHeight(slide));
        glm::vec3 delta = slide - position;
        delta.y = 0.0f;
        if (glm::dot(delta, delta) > glm::dot(moved, moved) &&
            !collision.blocksVehicle(boundsAt(slide, yaw))) moved = delta;
    }
    position += moved;

    float landedGround = surfaceHeight(position);
    glm::vec3 vertCandidate(position.x, std::max(next.y, landedGround), position.z);
    if (!collision.blocksVehicle(boundsAt(vertCandidate, yaw))) {
        if (verticalVelocity <= 0.0f && next.y <= landedGround) {
            position.y = landedGround;
            verticalVelocity = 0.0f;
            grounded = true;
        } else {
            position.y = vertCandidate.y;
        }
    } else if (verticalVelocity <= 0.0f) {
        // Resting on top of an obstacle keeps controls and jump responsive.
        verticalVelocity = 0.0f;
        grounded = true;
    }
    velocity = moved / h;
    boosting = false;
}

void CarController::stepSubstep(float h, float throttle, const CarInput &input,
                                const CollisionSystem &collision,
                                const SurfaceHeight &surfaceHeight, bool collisionEnabled)
{
    if (collisionEnabled && collision.blocksVehicle(boundsAt(position, yaw))) {
        escapePenetration(position, yaw, collision, surfaceHeight,
                          [this](const glm::vec3 &p, float heading) { return boundsAt(p, heading); });
    }
    if (crashBounceCooldown > 0.0f) crashBounceCooldown = std::max(0.0f, crashBounceCooldown - h);
    if (padBoostTimer > 0.0f) padBoostTimer = std::max(0.0f, padBoostTimer - h);
    if (throttle < 0.0f || input.handbrake) padBoostTimer = 0.0f;

    float hereGround = surfaceHeight(position);
    coyoteTimer = (grounded || position.y <= hereGround + 0.35f)
        ? 0.15f : std::max(0.0f, coyoteTimer - h);

    if (input.jump && coyoteTimer > 0.0f && verticalVelocity <= 0.5f) {
        verticalVelocity = jumpSpeed;
        grounded = false;
        jumpOccurred = true;
        coyoteTimer = 0.0f;
        climbTime = 0.0f;
        smoothClimbVy = 0.0f;
    }

    float previousSpeed = glm::length(velocity);
    float speed = getSpeed();
    bool boostRequested = input.boost && throttle > 0.0f;
    bool wantsManualBoost = grounded && boostRequested && speed >= 0.0f && boostFuel > 0.0f && !boostExhausted;
    bool wantsPadBoost = grounded && padBoostTimer > 0.0f && throttle >= 0.0f && !input.handbrake;
    bool wantsBoost = wantsManualBoost || wantsPadBoost;

    steering = approach(steering, glm::clamp(input.steering, -1.0f, 1.0f), steeringResponse * h);
    float speedFraction = std::min(std::abs(speed) / 5.0f, 1.0f);
    float boostReduction = 1.0f + std::max(previousSpeed - forwardSpeed, 0.0f) * 0.015f;
    float turnRate = (115.0f * pi / 180.0f) * speedFraction / boostReduction;
    if (!grounded) turnRate *= 0.45f;
    bool looseGrip = grounded && input.handbrake && previousSpeed > 3.0f;
    if (looseGrip) turnRate *= 1.3f;

    float nextYaw = std::remainder(yaw + steering * turnRate * (speed < 0.0f ? -1.0f : 1.0f) * h, 2.0f * pi);
    if (!collisionEnabled || !collision.blocksVehicle(boundsAt(position, nextYaw))) yaw = nextYaw;

    // Heading and movement are separate so tire grip removes lateral slip smoothly.
    // Splitting velocity into forward and sideways components lets drifting drop sideways friction
    // while keeping forward speed until you release handbrake.
    glm::vec3 heading = forward();
    glm::vec3 right(-heading.z, 0.0f, heading.x);
    if (grounded) {
        speed = glm::dot(velocity, heading);
        float sideways = glm::dot(velocity, right);
        if (throttle * speed < 0.0f) {
            speed = approach(speed, 0.0f, braking * h);
        } else if (wantsPadBoost && throttle == 0.0f) {
            speed = approach(speed, boostSpeed, boostAcceleration * h);
        } else if (throttle == 0.0f) {
            speed = approach(speed, 0.0f, (input.handbrake ? 2.0f : coastDeceleration) * h);
        } else {
            float limit = throttle > 0.0f ? (wantsBoost ? boostSpeed : forwardSpeed) : reverseSpeed;
            float target = throttle * limit;
            float engineAccel = wantsBoost ? boostAcceleration
                : (throttle < 0.0f ? reverseAcceleration : acceleration);
            float rate = std::abs(speed) > std::abs(target) ? coastDeceleration : engineAccel;
            speed = approach(speed, target, rate * h);
        }
        if (input.handbrake) speed = approach(speed, 0.0f, handbrakeDrag * h);
        sideways *= std::exp(-(looseGrip ? driftGrip : normalGrip) * h);
        velocity = heading * speed + right * sideways;

        float limit = wantsBoost ? boostSpeed : std::max(forwardSpeed, previousSpeed - coastDeceleration * h);
        float magnitude = glm::length(velocity);
        if (magnitude > limit) velocity *= limit / magnitude;
    }

    bool wasGrounded = grounded;
    glm::vec3 next = stepVerticalMotion(h, position + velocity * h, surfaceHeight(position + velocity * h));
    if (!collisionEnabled || !collision.blocksVehicle(boundsAt(next, yaw))) {
        position = next;
        boosting = grounded && wantsBoost && speed > 0.0f;
    } else {
        resolveBlockedMove(h, next, hereGround, wasGrounded, collision, surfaceHeight);
    }

    drifting = grounded && looseGrip && glm::length(velocity) > 3.0f &&
               std::abs(glm::dot(velocity, right)) > 0.7f;
    if (wantsManualBoost && !wantsPadBoost) {
        boostFuel = std::max(0.0f, boostFuel - boostDrainRate * h);
        if (boostFuel <= 0.0f) boostExhausted = true;
    } else {
        boostFuel = std::min(boostMax, boostFuel + boostRechargeRate * h);
        if (boostExhausted && boostFuel >= boostResumeThreshold) boostExhausted = false;
    }
}

void CarController::update(float deltaTime, const CarInput &input,
                           const CollisionSystem &collision, const SurfaceHeight &surfaceHeight,
                           bool collisionEnabled)
{
    boosting = false;
    drifting = false;
    if (!std::isfinite(deltaTime) || deltaTime <= 0.0f) return;
    float throttle = glm::clamp(input.throttle, -1.0f, 1.0f);

    // Split long frames into 1/120s substeps so driving and collision stay deterministic.
    float remaining = std::min(deltaTime, 0.1f);
    while (remaining > 0.000001f) {
        float h = std::min(remaining, 1.0f / 120.0f);
        stepSubstep(h, throttle, input, collision, surfaceHeight, collisionEnabled);
        remaining -= h;
    }
}
