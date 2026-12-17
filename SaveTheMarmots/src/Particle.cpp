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

void Particle::load(glm::vec3 start, ParticleStyle style)
{
    rebirth(0.0f, start, style);
}

void Particle::rebirth(float t, glm::vec3 start, ParticleStyle style)
{
    if (style == ParticleStyle::JETPACK) {
        x = start + glm::vec3(randFloat(-0.16f, 0.16f), 0.0f, randFloat(-0.10f, 0.10f));
        v.x = randFloat(-1.6f, 1.6f);
        v.y = randFloat(-7.5f, -3.5f);
        v.z = randFloat(-1.6f, 1.6f);
        lifespan = randFloat(0.20f, 0.48f);
        color = glm::vec4(1.0f, randFloat(0.35f, 0.9f), randFloat(0.02f, 0.18f), 1.0f);
    } else if (style == ParticleStyle::METEOR_TRAIL) {
        x = start + glm::vec3(randFloat(-1.1f, 1.1f), randFloat(0.0f, 1.2f), randFloat(-1.1f, 1.1f));
        v.x = randFloat(-3.8f, 3.8f);
        v.y = randFloat(5.5f, 14.0f);
        v.z = randFloat(-3.8f, 3.8f);
        lifespan = randFloat(0.45f, 0.95f);
        color = glm::vec4(1.0f, randFloat(0.18f, 0.88f), randFloat(0.0f, 0.14f), 1.0f);
    } else if (style == ParticleStyle::ROCKET_JUMP) {
        x = start + glm::vec3(randFloat(-0.65f, 0.65f), randFloat(-0.1f, 0.25f), randFloat(-0.65f, 0.65f));
        v.x = randFloat(-5.5f, 5.5f);
        v.y = randFloat(-10.5f, -4.5f);
        v.z = randFloat(-5.5f, 5.5f);
        lifespan = randFloat(0.22f, 0.50f);
        if (randFloat(0.0f, 1.0f) < 0.45f) {
            color = glm::vec4(randFloat(0.40f, 0.90f), randFloat(0.88f, 1.0f), 1.0f, 1.0f);
        } else {
            color = glm::vec4(1.0f, randFloat(0.40f, 0.85f), randFloat(0.04f, 0.22f), 1.0f);
        }
    } else if (style == ParticleStyle::DRIFT_SMOKE) {
        x = start + glm::vec3(randFloat(-0.22f, 0.22f), randFloat(0.0f, 0.14f), randFloat(-0.22f, 0.22f));
        v.x = randFloat(-2.6f, 2.6f);
        v.y = randFloat(1.5f, 3.8f);
        v.z = randFloat(-2.6f, 2.6f);
        lifespan = randFloat(0.28f, 0.55f);
        float shade = randFloat(0.68f, 0.96f);
        color = glm::vec4(shade, shade, shade, 1.0f);
    } else {
        // Start at the emitter, then let the spark move on its own.
        x = start;
        v.x = randFloat(-4.0f, 4.0f);
        v.y = randFloat(2.0f, 6.0f);
        v.z = randFloat(-4.0f, 4.0f);
        // Vary lifetimes so a held stream respawns gradually.
        lifespan = randFloat(0.35f, 0.9f);
        color = glm::vec4(1.0f, randFloat(0.35f, 0.9f), randFloat(0.02f, 0.18f), 1.0f);
    }
    tEnd = t + lifespan;
}

void Particle::update(float t, float h, const glm::vec3 &g, glm::vec3 start, bool emitting,
                      ParticleStyle style)
{
    // Recycle dead particles while emitting; otherwise let the burst finish.
    if (t >= tEnd) {
        if (!emitting) {
            color.a = 0.0f;
            return;
        }
        rebirth(t, start, style);
    }
    glm::vec3 accel = style == ParticleStyle::METEOR_TRAIL ? glm::vec3(0.0f, 2.5f, 0.0f) : g;
    v += h * (accel - d * v);
    x += h * v;
    // From reference: fade alpha from 1 at birth to 0 at the end of its lifetime.
    color.a = glm::clamp((tEnd - (t + h)) / lifespan, 0.0f, 1.0f);
}
