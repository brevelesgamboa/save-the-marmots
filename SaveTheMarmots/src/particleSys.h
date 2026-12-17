// Particle system adapted from reference by S. Sueda and Z. Wood.
#pragma once

#include <memory>
#include <vector>
#include <glad/glad.h>
#include <glm/glm.hpp>
#include "Particle.h"

class Program;

class particleSys
{
public:
    explicit particleSys(glm::vec3 source, int count = 300,
                         ParticleStyle style = ParticleStyle::BURST);
    ~particleSys();
    particleSys(const particleSys &) = delete;
    particleSys &operator=(const particleSys &) = delete;

    void gpuSetup();
    void drawMe(const std::shared_ptr<Program> &prog);
    void update(float deltaTime, bool emitting);
    void reSet();
    void clear();
    void emitBurstAt(const glm::vec3 &source, int count, ParticleStyle burstStyle);
    void setCamera(const glm::mat4 &camera) { viewMatrix = camera; }
    void setSource(glm::vec3 source) { start = source; }

private:
    struct SortEntry
    {
        float camZ;
        int idx;
    };

    int numP = 300;
    int activeCount = 0;
    int spawnCursor = 0;
    ParticleStyle style = ParticleStyle::BURST;
    std::vector<Particle> particles;
    float t = 0.0f; // System time in seconds; reSet() starts a new burst.
    glm::vec3 g{0.0f, -9.8f, 0.0f};
    glm::vec3 start;
    glm::mat4 viewMatrix{1.0f};
    std::vector<SortEntry> sortScratch;
    std::vector<GLfloat> points;
    std::vector<GLfloat> pointColors;
    GLuint vertArrObj = 0, vertBuffObj = 0, colorBuffObj = 0;
};
