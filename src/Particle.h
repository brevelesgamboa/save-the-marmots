// Particle class adapted from reference by S. Sueda and Z. Wood.
#pragma once

#include <glm/glm.hpp>

class Particle
{
public:
    explicit Particle(glm::vec3 start);
    void load(glm::vec3 start);
    void rebirth(float t, glm::vec3 start);
    void update(float t, float h, const glm::vec3 &g, glm::vec3 start, bool emitting);
    const glm::vec3 &getPosition() const { return x; }
    const glm::vec3 &getVelocity() const { return v; }
    const glm::vec4 &getColor() const { return color; }

private:
    float d = 1.5f; // Drag strength.
    glm::vec3 x;
    glm::vec3 v{0.0f};
    float lifespan = 1.0f; // Lifetime in seconds.
    float tEnd = 0.0f;     // Time when this particle expires.
    glm::vec4 color{1.0f, 1.0f, 1.0f, 0.0f};
};
