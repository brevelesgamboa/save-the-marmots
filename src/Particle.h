// Particle class adapted from reference by S. Sueda and Z. Wood.
#pragma once

#include <glm/glm.hpp>

enum class ParticleStyle
{
    BURST,
    JETPACK,
    METEOR_TRAIL,
    ROCKET_JUMP,
    DRIFT_SMOKE
};

class Particle
{
public:
    Particle() = default;
    explicit Particle(glm::vec3 start);
    void load(glm::vec3 start, ParticleStyle style = ParticleStyle::BURST);
    void rebirth(float t, glm::vec3 start, ParticleStyle style = ParticleStyle::BURST);
    void update(float t, float h, const glm::vec3 &g, glm::vec3 start, bool emitting,
                ParticleStyle style = ParticleStyle::BURST);
    void expire() { tEnd = -1.0f; color.a = 0.0f; }
    bool isAlive() const { return color.a > 0.001f; }
    const glm::vec3 &getPosition() const { return x; }
    const glm::vec3 &getVelocity() const { return v; }
    const glm::vec4 &getColor() const { return color; }

private:
    float d = 1.5f; // Drag strength.
    glm::vec3 x{0.0f};
    glm::vec3 v{0.0f};
    float lifespan = 1.0f; // Lifetime in seconds.
    float tEnd = -1.0f;    // Time when this particle expires.
    glm::vec4 color{1.0f, 1.0f, 1.0f, 0.0f};
};
