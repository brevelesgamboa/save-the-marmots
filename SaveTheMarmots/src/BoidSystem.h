#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <random>
#include <vector>
#include <glm/glm.hpp>

#include "Collision.h"

struct Boid
{
    // Position is the center of the robot's collision sphere.
    glm::vec3 position;
    glm::vec3 velocity;
    // Covers the body and swinging limbs.
    float radius = 1.6f;
    // Car contact follows the visible body; flock spacing includes the limbs.
    float contactRadius = 0.85f;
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
    using SurfaceHeight = std::function<float(float, float)>;

    bool separationEnabled = true;
    bool alignmentEnabled = true;
    bool leaderFollowingEnabled = true;

    void setBounds(const glm::vec2 &minXZ, const glm::vec2 &maxXZ);
    void setSpawnBounds(const glm::vec2 &minXZ, const glm::vec2 &maxXZ);
    // Set terrain/ground height callback before reset().
    void setSurfaceHeight(const SurfaceHeight &fn);
    // Set rock spheres and building boxes before reset() so robots spawn in clear space.
    void setObstacles(const std::vector<BoidObstacle> &obstacles);
    void setBoxObstacles(const std::vector<AABB> &boxes);
    // Return one burst position per destroyed robot. The first survivor leads.
    std::vector<glm::vec3> destroyInContact(const OrientedBox &carBounds);
    // Reset using the configured count/seed or update them.
    void reset();
    void reset(std::size_t count, std::uint32_t seed);
    void update(float deltaTime);

    const std::vector<Boid> &getBoids() const { return boids; }
    const std::vector<BoidObstacle> &getObstacles() const { return obstacles; }
    const glm::vec2 &getBoundsMin() const { return boundsMin; }
    const glm::vec2 &getBoundsMax() const { return boundsMax; }

private:
    std::vector<Boid> boids;
    std::vector<BoidObstacle> obstacles;
    std::vector<AABB> boxObstacles;
    SurfaceHeight surfaceHeight;
    std::mt19937 random{4710};
    glm::vec2 boundsMin{-36.0f, -34.0f}; // X/Z limits of the patrol zone.
    glm::vec2 boundsMax{36.0f, 24.0f};
    glm::vec2 spawnMin{-11.0f, 6.0f};
    glm::vec2 spawnMax{11.0f, 21.0f};
    bool hasCustomSpawnBounds = false;
    std::size_t defaultCount = 18;
    std::uint32_t defaultSeed = 4710;

    float heightAt(float x, float z) const;
    float randomFloat(float minimum, float maximum);
    bool canOccupy(const glm::vec3 &position, float radius) const;
    glm::vec3 flockAcceleration(std::size_t index) const;
    glm::vec3 obstacleAcceleration(const Boid &boid) const;
    void step(float deltaTime);
};
