#include "BoidSystem.h"

#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>

namespace
{
void require(bool condition, const std::string &message)
{
    if (!condition) throw std::runtime_error(message);
}

bool near(const glm::vec3 &a, const glm::vec3 &b, float tolerance = 0.001f)
{
    return glm::length(a - b) < tolerance;
}

void configureYard(BoidSystem &system)
{
    system.setObstacles({{{-18, 3, -16}, 6.1f}, {{18, 3, -16}, 6.1f},
                         {{-18, 3, 8}, 6.1f}, {{18, 3, 8}, 6.1f}});
}

void checkValid(const BoidSystem &system)
{
    for (const auto &boid : system.getBoids()) {
        for (int axis = 0; axis < 3; ++axis) {
            require(std::isfinite(boid.position[axis]) && std::isfinite(boid.velocity[axis]),
                    "Simulation produced a non-finite value");
        }
        require(boid.position.x >= system.getBoundsMin().x + boid.radius - 0.001f &&
                boid.position.x <= system.getBoundsMax().x - boid.radius + 0.001f &&
                boid.position.z >= system.getBoundsMin().y + boid.radius - 0.001f &&
                boid.position.z <= system.getBoundsMax().y - boid.radius + 0.001f,
                "Robot's bounding sphere escaped the yard");
        require(std::abs(boid.position.y - 1.1f) < 0.001f && boid.velocity.y == 0.0f,
                "Ground robot left its movement plane");
        require(glm::length(boid.velocity) <= 8.001f, "Speed limit exceeded");
        for (const auto &obstacle : system.getObstacles()) {
            require(glm::length(boid.position - obstacle.center) >=
                        boid.radius + obstacle.radius,
                    "Robot penetrated an obstacle sphere");
        }
    }
}

void testSpawnAndReset()
{
    BoidSystem system;
    configureYard(system);
    system.reset();
    require(system.getBoids().size() == 18, "Wrong flock size");
    checkValid(system);
    auto initial = system.getBoids();
    for (std::size_t i = 0; i < initial.size(); ++i) {
        require(glm::length(initial[i].velocity) > 0, "Robot spawned without velocity");
        for (std::size_t j = 0; j < i; ++j) {
            require(glm::length(initial[i].position - initial[j].position) >
                        initial[i].radius + initial[j].radius,
                    "Robots overlapped at spawn");
        }
    }
    system.update(0.1f);
    system.reset();
    for (std::size_t i = 0; i < initial.size(); ++i) {
        require(near(system.getBoids()[i].position, initial[i].position) &&
                near(system.getBoids()[i].velocity, initial[i].velocity),
                "Reset did not reproduce the initial demonstration");
    }
    system.reset(1, 10);
    auto firstHeading = system.getBoids().front().velocity;
    system.reset(1, 11);
    require(!near(firstHeading, system.getBoids().front().velocity),
            "Leader heading did not change with the random seed");
}

void testInvalidTimeAndEmptyFlock()
{
    BoidSystem system;
    system.update(1.0f);
    system.reset(0);
    system.update(0.1f);
    require(system.getBoids().empty(), "Empty flock gained robots");
    system.reset(1);
    auto initial = system.getBoids().front();
    for (float dt : {0.0f, -0.5f, std::numeric_limits<float>::infinity(),
                     std::numeric_limits<float>::quiet_NaN()}) {
        system.update(dt);
        require(near(system.getBoids().front().position, initial.position) &&
                near(system.getBoids().front().velocity, initial.velocity),
                "Invalid elapsed time changed the simulation");
    }
}

void testLeaderBoundaryBounces()
{
    BoidSystem system;
    system.reset(1);
    auto initialVelocity = system.getBoids().front().velocity;
    bool changedDirection = false;
    for (int frame = 0; frame < 1800; ++frame) {
        system.update(1.0f / 30.0f);
        checkValid(system);
        const auto &leader = system.getBoids().front();
        require(std::abs(glm::length(leader.velocity) - 5.0f) < 0.001f,
                "Boundary bounce changed leader speed");
        changedDirection |= !near(leader.velocity, initialVelocity, 0.1f);
    }
    require(changedDirection, "Leader never redirected at a scene boundary");
}

void testForceSwitches()
{
    for (int force = 0; force < 3; ++force) {
        BoidSystem baseline, enabled;
        baseline.reset(18, 88);
        enabled.reset(18, 88);
        baseline.separationEnabled = baseline.alignmentEnabled = baseline.leaderFollowingEnabled = false;
        enabled.separationEnabled = force == 0;
        enabled.alignmentEnabled = force == 1;
        enabled.leaderFollowingEnabled = force == 2;
        for (int frame = 0; frame < 30; ++frame) {
            baseline.update(1.0f / 120.0f);
            enabled.update(1.0f / 120.0f);
        }
        float difference = 0.0f;
        for (std::size_t i = 1; i < baseline.getBoids().size(); ++i) {
            difference += glm::length(baseline.getBoids()[i].velocity - enabled.getBoids()[i].velocity);
        }
        require(difference > 0.1f, "An individual flocking force had no effect");
        require(near(baseline.getBoids().front().velocity, enabled.getBoids().front().velocity),
                "Follower force altered the autonomous leader");
    }
}

void testFrameRateIndependence()
{
    BoidSystem slow, normal, fast;
    for (auto *system : {&slow, &normal, &fast}) {
        configureYard(*system);
        system->reset();
    }
    for (int frame = 0; frame < 90; ++frame) slow.update(1.0f / 30.0f);
    for (int frame = 0; frame < 180; ++frame) normal.update(1.0f / 60.0f);
    for (int frame = 0; frame < 360; ++frame) fast.update(1.0f / 120.0f);
    for (std::size_t i = 0; i < slow.getBoids().size(); ++i) {
        require(near(slow.getBoids()[i].position, fast.getBoids()[i].position, 0.02f) &&
                near(normal.getBoids()[i].position, fast.getBoids()[i].position, 0.02f),
                "Equivalent elapsed time diverged at 30/60/120 FPS");
    }
}

void testLongRunningCollisions()
{
    for (unsigned seed : {7u, 42u, 4710u}) {
        for (bool forces : {true, false}) {
            BoidSystem system;
            configureYard(system);
            system.reset(18, seed);
            system.separationEnabled = system.alignmentEnabled = system.leaderFollowingEnabled = forces;
            float travel = 0.0f;
            for (int frame = 0; frame < 1800; ++frame) {
                auto previous = system.getBoids();
                // Include occasional slow frames to exercise swept collisions.
                system.update(frame % 90 == 0 ? 0.1f : 1.0f / 30.0f);
                checkValid(system);
                for (std::size_t i = 0; i < previous.size(); ++i) {
                    float distance = glm::length(system.getBoids()[i].position - previous[i].position);
                    require(distance < 0.801f, "Robot teleported during collision response");
                    travel += distance;
                }
            }
            require(travel > 2000.0f, "Flock stopped moving in the obstacle yard");
        }
    }
}
}

int main()
{
    try {
        testSpawnAndReset();
        testInvalidTimeAndEmptyFlock();
        testLeaderBoundaryBounces();
        testForceSwitches();
        testFrameRateIndependence();
        testLongRunningCollisions();
        std::cout << "Passed: spawn/reset, invalid time, leader bounces, force isolation, "
                     "30/60/120 FPS, and six long obstacle simulations.\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "Boid simulation test failed: " << error.what() << '\n';
        return 1;
    }
}
