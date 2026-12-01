#include "BoidSystem.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace
{
constexpr float pi = 3.14159265359f;
constexpr float leaderSpeed = 5.0f;
constexpr float maxSpeed = 8.0f;
constexpr float maxAcceleration = 18.0f;
constexpr float separationDistance = 6.0f;
constexpr float neighborDistance = 14.0f;
// Movement stays on X/Z; Y is the height of each collision sphere's center.
constexpr float groundHeight = 1.1f;

float lengthSquared(const glm::vec3 &v)
{
    return glm::dot(v, v);
}

glm::vec3 limited(glm::vec3 v, float maximum)
{
    float squared = lengthSquared(v);
    if (squared > maximum * maximum) v *= maximum / std::sqrt(squared);
    return v;
}

glm::vec3 direction(const glm::vec3 &v, const glm::vec3 &fallback)
{
    float squared = lengthSquared(v);
    return squared > 0.000001f ? v / std::sqrt(squared) : fallback;
}

glm::vec3 rotateXZ(const glm::vec3 &v, float angle)
{
    float c = std::cos(angle), s = std::sin(angle);
    return glm::vec3(c * v.x - s * v.z, 0.0f, s * v.x + c * v.z);
}

glm::vec3 steer(const glm::vec3 &desiredVelocity, const glm::vec3 &velocity)
{
    // Limit steering acceleration to keep turns smooth.
    return limited((desiredVelocity - velocity) * 3.0f, maxAcceleration);
}

// Predict contact along the movement segment using its closest point to the rock.
// A collision occurs when the distance is less than the combined sphere radii.
bool willHit(const glm::vec3 &from, const glm::vec3 &to, float radius,
             const BoidObstacle &obstacle)
{
    glm::vec3 segment = to - from;
    float squared = lengthSquared(segment);
    float t = squared > 0.000001f
        ? glm::clamp(glm::dot(obstacle.center - from, segment) / squared, 0.0f, 1.0f)
        : 0.0f;
    // Leave a small gap to avoid repeated contacts from rounding.
    float combinedRadius = radius + obstacle.radius + 0.05f;
    return lengthSquared(from + t * segment - obstacle.center)
        <= combinedRadius * combinedRadius;
}
}

float BoidSystem::randomFloat(float minimum, float maximum)
{
    return std::uniform_real_distribution<float>(minimum, maximum)(random);
}

void BoidSystem::setObstacles(const std::vector<BoidObstacle> &newObstacles)
{
    obstacles = newObstacles;
}

bool BoidSystem::canOccupy(const glm::vec3 &position, float radius) const
{
    if (position.x < boundsMin.x + radius || position.x > boundsMax.x - radius ||
        position.z < boundsMin.y + radius || position.z > boundsMax.y - radius) {
        return false;
    }
    for (const auto &obstacle : obstacles) {
        if (willHit(position, position, radius, obstacle)) return false;
    }
    return true;
}

void BoidSystem::reset(std::size_t count, std::uint32_t seed)
{
    random.seed(seed);
    boids.clear();
    float heading = randomFloat(-pi, pi);
    for (std::size_t i = 0; i < count; ++i) {
        Boid boid;
        bool placed = false;
        for (int attempt = 0; attempt < 2000 && !placed; ++attempt) {
            // Try near the entrance first, then use the whole yard if needed.
            boid.position = attempt < 300
                ? glm::vec3(randomFloat(-11.0f, 11.0f), groundHeight, randomFloat(6.0f, 21.0f))
                : glm::vec3(randomFloat(boundsMin.x, boundsMax.x), groundHeight,
                            randomFloat(boundsMin.y, boundsMax.y));
            placed = canOccupy(boid.position, boid.radius);
            // Spawn without overlaps; separation handles spacing during movement.
            for (const auto &other : boids) {
                float spacing = boid.radius + other.radius + 0.3f;
                if (lengthSquared(boid.position - other.position) < spacing * spacing) {
                    placed = false;
                    break;
                }
            }
        }
        if (!placed) throw std::runtime_error("No free space to spawn the robot flock.");
        float angle = heading + (i == 0 ? 0.0f : randomFloat(-0.35f, 0.35f));
        boid.velocity = glm::vec3(std::cos(angle), 0.0f, std::sin(angle)) * leaderSpeed;
        boids.push_back(boid);
    }
}

glm::vec3 BoidSystem::flockAcceleration(std::size_t index) const
{
    const auto &boid = boids[index];
    glm::vec3 separation(0.0f), alignment(0.0f);
    int neighborCount = 0;
    for (std::size_t i = 0; i < boids.size(); ++i) {
        if (i == index) continue;
        glm::vec3 away = boid.position - boids[i].position;
        float squared = lengthSquared(away);
        if (squared < separationDistance * separationDistance) {
            // Closer neighbors push harder: away / distance squared.
            // Pick a direction if two robots are at the same position.
            separation += squared > 0.000001f ? away / squared
                : glm::vec3(index > i ? 1.0f : -1.0f, 0.0f, 0.0f);
        }
        if (squared < neighborDistance * neighborDistance) {
            alignment += boids[i].velocity;
            ++neighborCount;
        }
    }

    glm::vec3 acceleration(0.0f);
    // From reference: weight separation, alignment, and leader following.
    if (separationEnabled && lengthSquared(separation) > 0.000001f) {
        acceleration += 1.5f * steer(direction(separation, glm::vec3(1, 0, 0)) * maxSpeed,
                                     boid.velocity);
    }
    if (alignmentEnabled && neighborCount > 0) {
        // Match the average velocity of nearby robots.
        acceleration += 0.3f * steer(alignment / float(neighborCount), boid.velocity);
    }
    if (leaderFollowingEnabled) {
        glm::vec3 towardLeader = boids.front().position - boid.position;
        // Match the leader's velocity while closing the gap to it.
        glm::vec3 desired = limited(boids.front().velocity + towardLeader * 1.2f, maxSpeed);
        acceleration += 0.2f * steer(desired, boid.velocity);
    }
    return acceleration;
}

glm::vec3 BoidSystem::obstacleAcceleration(const Boid &boid) const
{
    // Look ahead 0.65 seconds and steer sideways before reaching a rock.
    glm::vec3 acceleration(0.0f);
    glm::vec3 forward = direction(boid.velocity, glm::vec3(0, 0, -1));
    glm::vec3 side(-forward.z, 0.0f, forward.x);
    for (const auto &obstacle : obstacles) {
        if (!willHit(boid.position, boid.position + boid.velocity * 0.65f,
                     boid.radius + 0.5f, obstacle)) continue;
        glm::vec3 away = boid.position - obstacle.center;
        away.y = 0.0f;
        float sign = glm::dot(away, side) >= 0.0f ? 1.0f : -1.0f;
        glm::vec3 desired = direction(forward + 2.0f * sign * side,
                                      -forward) * glm::length(boid.velocity);
        acceleration += 1.8f * steer(desired, boid.velocity);
    }
    return acceleration;
}

void BoidSystem::step(float deltaTime)
{
    // Use the same positions for every force calculation before swapping states.
    auto next = boids;
    for (std::size_t i = 0; i < boids.size(); ++i) {
        const auto &boid = boids[i];
        glm::vec3 acceleration = obstacleAcceleration(boid);
        // Only followers receive the three flocking forces.
        if (i != 0) acceleration += flockAcceleration(i);
        // Update velocity first, then use it to move the robot.
        glm::vec3 velocity = boid.velocity + limited(acceleration, maxAcceleration) * deltaTime;
        // Followers can catch the leader; minimum speed keeps headings stable.
        float speed = i == 0 ? leaderSpeed : glm::clamp(glm::length(velocity), 1.5f, maxSpeed);
        velocity = direction(velocity, glm::vec3(0, 0, -1)) * speed;

        glm::vec3 proposed = boid.position + velocity * deltaTime;
        bool hitX = proposed.x < boundsMin.x + boid.radius || proposed.x > boundsMax.x - boid.radius;
        bool hitZ = proposed.z < boundsMin.y + boid.radius || proposed.z > boundsMax.y - boid.radius;
        if (hitX || hitZ) {
            // Bounce off the yard boundary with a small random turn.
            if (hitX) velocity.x = -velocity.x;
            if (hitZ) velocity.z = -velocity.z;
            velocity = rotateXZ(velocity, randomFloat(-0.18f, 0.18f));
            // Keep the random turn pointed back into the yard.
            if (hitX) velocity.x = std::copysign(std::abs(velocity.x),
                proposed.x < boundsMin.x + boid.radius ? 1.0f : -1.0f);
            if (hitZ) velocity.z = std::copysign(std::abs(velocity.z),
                proposed.z < boundsMin.y + boid.radius ? 1.0f : -1.0f);
        }

        // Reflect predicted rock contacts, then add a small random turn.
        for (const auto &obstacle : obstacles) {
            if (!willHit(boid.position, boid.position + velocity * deltaTime,
                         boid.radius, obstacle)) continue;
            glm::vec3 away = boid.position - obstacle.center;
            away.y = 0.0f;
            away = direction(away, -direction(velocity, glm::vec3(0, 0, -1)));
            velocity = glm::dot(velocity, away) < 0.0f
                ? glm::reflect(velocity, away) : away * speed;
            velocity = rotateXZ(velocity, randomFloat(-0.22f, 0.22f));
            if (glm::dot(velocity, away) < 0.1f * speed) velocity = away * speed;
        }

        proposed = boid.position + velocity * deltaTime;
        // A turn away from one rock can lead into another; reject blocked moves.
        bool clear = canOccupy(proposed, boid.radius);
        for (const auto &obstacle : obstacles) {
            if (willHit(boid.position, proposed, boid.radius, obstacle)) clear = false;
        }
        next[i].position = clear ? proposed : boid.position;
        next[i].velocity = velocity;
    }
    boids.swap(next);
}

void BoidSystem::update(float deltaTime)
{
    if (!std::isfinite(deltaTime) || deltaTime <= 0.0f || boids.empty()) return;
    // Cap long frames at 0.1 seconds and split them into 1/120-second steps.
    float remaining = std::min(deltaTime, 0.1f);
    while (remaining > 0.000001f) {
        float h = std::min(remaining, 1.0f / 120.0f);
        step(h);
        remaining -= h;
    }
}
