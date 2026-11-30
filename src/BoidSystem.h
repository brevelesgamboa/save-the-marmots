#pragma once

#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>
#include <glm/glm.hpp>

struct Boid
{
    // Positions are sphere centers; rendering places the robot's feet below this.
    glm::vec3 position;
    glm::vec3 velocity;
    // Conservative sphere for the 2.2-unit-tall robot, including swinging limbs.
    float radius = 1.6f;
};

struct BoidObstacle
{
    glm::vec3 center;
    float radius;
};

// Index 0 is the autonomous leader; all other boids use separation, alignment,
// and attraction to the leader to move as a flock.
// CPU simulation only: no OpenGL state or mesh ownership.
class BoidSystem
{
public:
    bool separationEnabled = true;
    bool alignmentEnabled = true;
    bool leaderFollowingEnabled = true;

    // Configure obstacles before resetting so robots spawn clear of geometry.
    void setObstacles(const std::vector<BoidObstacle> &obstacles);
    // A fixed seed makes the random initial direction repeatable for demos/tests.
    // Passing a different seed produces a different starting flock.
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
