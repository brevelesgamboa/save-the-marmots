// Particle rebirth and updates adapted from reference by S. Sueda and Z. Wood.
#include "Particle.h"

#include <cstdlib>

namespace
{
float randFloat(float low, float high)
{
    float r = std::rand() / float(RAND_MAX);
    return (1.0f - r) * low + r * high;
}
}

Particle::Particle(glm::vec3 start) : x(start) {}

void Particle::load(glm::vec3 start)
{
    rebirth(0.0f, start);
}

void Particle::rebirth(float t, glm::vec3 start)
{
    // Start at the emitter, then let the spark move on its own.
    x = start;
    v.x = randFloat(-4.0f, 4.0f);
    v.y = randFloat(2.0f, 6.0f);
    v.z = randFloat(-4.0f, 4.0f);
    // Vary lifetimes so a held stream respawns gradually.
    lifespan = randFloat(0.35f, 0.9f);
    tEnd = t + lifespan;
    color = glm::vec4(1.0f, randFloat(0.35f, 0.9f), randFloat(0.02f, 0.18f), 1.0f);
}

void Particle::update(float t, float h, const glm::vec3 &g, glm::vec3 start, bool emitting)
{
    // Recycle dead particles while emitting; otherwise let the burst finish.
    if (t >= tEnd) {
        if (!emitting) {
            color.a = 0.0f;
            return;
        }
        rebirth(t, start);
    }
    // Gravity pulls sparks down; drag slows them. Update velocity before position.
    v += h * (g - d * v);
    x += h * v;
    // From reference: fade alpha from 1 at birth to 0 at the end of its lifetime.
    color.a = glm::clamp((tEnd - (t + h)) / lifespan, 0.0f, 1.0f);
}
