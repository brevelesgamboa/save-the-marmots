// Buffers, sorting, and instancing adapted from reference by S. Sueda and Z. Wood.
#include "particleSys.h"

#include <algorithm>
#include <cmath>
#include "Program.h"

particleSys::particleSys(glm::vec3 source) : start(source) {}

particleSys::~particleSys()
{
    glDeleteBuffers(1, &vertBuffObj);
    glDeleteBuffers(1, &colorBuffObj);
    glDeleteVertexArrays(1, &vertArrObj);
}

void particleSys::gpuSetup()
{
    for (int i = 0; i < numP; ++i) {
        // Wait for K or a car boost before showing particles.
        particles.push_back(std::make_shared<Particle>(start));
    }

    glGenVertexArrays(1, &vertArrObj);
    glBindVertexArray(vertArrObj);
    glGenBuffers(1, &vertBuffObj);
    glBindBuffer(GL_ARRAY_BUFFER, vertBuffObj);
    glBufferData(GL_ARRAY_BUFFER, sizeof(points), points, GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
    glVertexAttribDivisor(0, 1);

    // Each instance has its own RGBA color as well as a position.
    glGenBuffers(1, &colorBuffObj);
    glBindBuffer(GL_ARRAY_BUFFER, colorBuffObj);
    glBufferData(GL_ARRAY_BUFFER, sizeof(pointColors), pointColors, GL_STREAM_DRAW);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 0, nullptr);
    glVertexAttribDivisor(1, 1);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void particleSys::reSet()
{
    // Restart all lifetimes for a fresh K burst.
    t = 0.0f;
    for (auto &particle : particles) particle->load(start);
}

void particleSys::update(float deltaTime, bool emitting)
{
    if (!std::isfinite(deltaTime) || deltaTime <= 0.0f) return;
    float h = std::min(deltaTime, 0.1f);
    for (auto &particle : particles) particle->update(t, h, g, start, emitting);
    t += h;

    // From reference: sort before drawing for alpha blending.
    // Copy positions and colors in the same order so they stay paired.
    std::sort(particles.begin(), particles.end(), sorter);
    for (int i = 0; i < numP; ++i) {
        const auto &pos = particles[i]->getPosition();
        const auto &col = particles[i]->getColor();
        for (int axis = 0; axis < 3; ++axis) points[i * 3 + axis] = pos[axis];
        for (int channel = 0; channel < 4; ++channel) pointColors[i * 4 + channel] = col[channel];
    }
    glBindBuffer(GL_ARRAY_BUFFER, vertBuffObj);
    glBufferData(GL_ARRAY_BUFFER, sizeof(points), points, GL_STREAM_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, colorBuffObj);
    glBufferData(GL_ARRAY_BUFFER, sizeof(pointColors), pointColors, GL_STREAM_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void particleSys::drawMe(const std::shared_ptr<Program> &prog)
{
    prog->bind();
    glBindVertexArray(vertArrObj);
    // From reference: one point per particle instance.
    glDrawArraysInstanced(GL_POINTS, 0, 1, numP);
    glBindVertexArray(0);
}
