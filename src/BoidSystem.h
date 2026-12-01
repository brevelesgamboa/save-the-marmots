#pragma once

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>
#include <glm/glm.hpp>

struct Boid
{
    // Position is the center of the robot's collision sphere.
    glm::vec3 position;
    glm::vec3 velocity;
    // Covers the body and swinging limbs.
    float radius = 1.6f;
};

struct BoidObstacle
{
    glm::vec3 center;
    float radius;
};

// Boid 0 is the leader. Followers combine separation, alignment, and a pull
// toward the leader. Drawing is handled separately in main.cpp.
class BoidSystem
{
public:
    bool separationEnabled = true;
    bool alignmentEnabled = true;
    bool leaderFollowingEnabled = true;

    // Set obstacles before reset() so robots spawn in clear space.
    void setObstacles(const std::vector<BoidObstacle> &obstacles);
    // Fixed seed repeats the starting flock for the demo.
    void reset(std::size_t count = 18, std::uint32_t seed = 4710);
    void update(float deltaTime);

    const std::vector<Boid> &getBoids() const { return boids; }
    const std::vector<BoidObstacle> &getObstacles() const { return obstacles; }
    const glm::vec2 &getBoundsMin() const { return boundsMin; }
    const glm::vec2 &getBoundsMax() const { return boundsMax; }

private:
    std::vector<Boid> boids;
    std::vector<BoidObstacle> obstacles;
    std::mt19937 random{4710};
    glm::vec2 boundsMin{-36.0f, -34.0f}; // X/Z limits of the factory yard.
    glm::vec2 boundsMax{36.0f, 24.0f};

    float randomFloat(float minimum, float maximum);
    bool canOccupy(const glm::vec3 &position, float radius) const;
    glm::vec3 flockAcceleration(std::size_t index) const;
    glm::vec3 obstacleAcceleration(const Boid &boid) const;
    void step(float deltaTime);
};
