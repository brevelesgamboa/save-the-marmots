// Buffers, sorting, and instancing adapted from reference by S. Sueda and Z. Wood.
#include "particleSys.h"

#include <algorithm>
#include <cmath>
#include "Program.h"

particleSys::particleSys(glm::vec3 source, int count, ParticleStyle particleStyle)
    : numP(std::max(count, 1)),
      style(particleStyle),
      start(source),
      points(static_cast<std::size_t>(std::max(count, 1)) * 3, 0.0f),
      pointColors(static_cast<std::size_t>(std::max(count, 1)) * 4, 0.0f)
{
}

particleSys::~particleSys()
{
    if (vertBuffObj) glDeleteBuffers(1, &vertBuffObj);
    if (colorBuffObj) glDeleteBuffers(1, &colorBuffObj);
    if (vertArrObj) glDeleteVertexArrays(1, &vertArrObj);
}

void particleSys::gpuSetup()
{
    particles.assign(static_cast<std::size_t>(numP), Particle(start));
    activeCount = 0;
    spawnCursor = 0;

    glGenVertexArrays(1, &vertArrObj);
    glBindVertexArray(vertArrObj);
    glGenBuffers(1, &vertBuffObj);
    glBindBuffer(GL_ARRAY_BUFFER, vertBuffObj);
    glBufferData(GL_ARRAY_BUFFER, points.size() * sizeof(GLfloat), points.data(), GL_STREAM_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
    glVertexAttribDivisor(0, 1);

    // Each instance has its own RGBA color as well as a position.
    glGenBuffers(1, &colorBuffObj);
    glBindBuffer(GL_ARRAY_BUFFER, colorBuffObj);
    glBufferData(GL_ARRAY_BUFFER, pointColors.size() * sizeof(GLfloat), pointColors.data(), GL_STREAM_DRAW);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 0, nullptr);
    glVertexAttribDivisor(1, 1);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void particleSys::reSet()
{
    // Restart all lifetimes for a fresh burst.
    t = 0.0f;
    spawnCursor = 0;
    for (auto &particle : particles) particle.load(start, style);
    activeCount = numP;
}

void particleSys::clear()
{
    t = 0.0f;
    activeCount = 0;
    spawnCursor = 0;
    for (auto &particle : particles) particle.expire();
}

void particleSys::emitBurstAt(const glm::vec3 &source, int count, ParticleStyle burstStyle)
{
    if (particles.empty() || count <= 0) return;
    int emitCount = std::min(count, numP);
    for (int i = 0; i < emitCount; ++i) {
        particles[static_cast<std::size_t>(spawnCursor)].rebirth(t, source, burstStyle);
        spawnCursor = (spawnCursor + 1) % numP;
    }
    activeCount = std::max(activeCount, 1);
}

void particleSys::update(float deltaTime, bool emitting)
{
    if (!std::isfinite(deltaTime) || deltaTime <= 0.0f) return;
    if (!emitting && activeCount == 0) return;

    float h = std::min(deltaTime, 0.1f);
    const float c02 = viewMatrix[0][2];
    const float c12 = viewMatrix[1][2];
    const float c22 = viewMatrix[2][2];
    const float c32 = viewMatrix[3][2];

    sortScratch.clear();
    sortScratch.reserve(static_cast<std::size_t>(numP));
    for (int i = 0; i < numP; ++i) {
        Particle &particle = particles[static_cast<std::size_t>(i)];
        if (emitting || particle.isAlive()) {
            particle.update(t, h, g, start, emitting, style);
            if (particle.isAlive()) {
                const glm::vec3 &pos = particle.getPosition();
                float camZ = c02 * pos.x + c12 * pos.y + c22 * pos.z + c32;
                sortScratch.push_back({camZ, i});
            }
        }
    }
    t += h;

    activeCount = static_cast<int>(sortScratch.size());
    if (activeCount == 0) return;

    // Sort only currently visible particles by camera-space Z (farthest first).
    std::sort(sortScratch.begin(), sortScratch.end(),
              [](const SortEntry &a, const SortEntry &b) { return a.camZ < b.camZ; });

    for (int i = 0; i < activeCount; ++i) {
        const Particle &particle = particles[static_cast<std::size_t>(sortScratch[static_cast<std::size_t>(i)].idx)];
        const glm::vec3 &pos = particle.getPosition();
        const glm::vec4 &col = particle.getColor();
        const std::size_t pOff = static_cast<std::size_t>(i) * 3;
        const std::size_t cOff = static_cast<std::size_t>(i) * 4;
        points[pOff] = pos.x;
        points[pOff + 1] = pos.y;
        points[pOff + 2] = pos.z;
        pointColors[cOff] = col.r;
        pointColors[cOff + 1] = col.g;
        pointColors[cOff + 2] = col.b;
        pointColors[cOff + 3] = col.a;
    }

    glBindBuffer(GL_ARRAY_BUFFER, vertBuffObj);
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(activeCount * 3 * sizeof(GLfloat)), points.data());
    glBindBuffer(GL_ARRAY_BUFFER, colorBuffObj);
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(activeCount * 4 * sizeof(GLfloat)), pointColors.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void particleSys::drawMe(const std::shared_ptr<Program> &prog)
{
    if (activeCount <= 0) return;
    prog->bind();
    glBindVertexArray(vertArrObj);
    // From reference: one point per active particle instance.
    glDrawArraysInstanced(GL_POINTS, 0, 1, activeCount);
    glBindVertexArray(0);
}
