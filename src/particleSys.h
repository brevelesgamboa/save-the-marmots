// Particle system adapted from reference by S. Sueda and Z. Wood.
#pragma once

#include <memory>
#include <vector>
#include <glad/glad.h>
#include <glm/glm.hpp>
#include "Particle.h"

class Program;

class ParticleSorter
{
public:
    bool operator()(const std::shared_ptr<Particle> &a,
                    const std::shared_ptr<Particle> &b) const
    {
        // From reference: sort by camera-space Z, farthest first.
        return (C * glm::vec4(a->getPosition(), 1.0f)).z
             < (C * glm::vec4(b->getPosition(), 1.0f)).z;
    }
    glm::mat4 C{1.0f};
};

class particleSys
{
public:
    explicit particleSys(glm::vec3 source);
    ~particleSys();
    void gpuSetup();
    void drawMe(const std::shared_ptr<Program> &prog);
    void update(float deltaTime, bool emitting);
    void reSet();
    void setCamera(const glm::mat4 &camera) { sorter.C = camera; }
    void setSource(glm::vec3 source) { start = source; }

private:
    static constexpr int numP = 300;
    std::vector<std::shared_ptr<Particle>> particles;
    float t = 0.0f; // System time in seconds; reSet() starts a new burst.
    glm::vec3 g{0.0f, -9.8f, 0.0f};
    glm::vec3 start;
    ParticleSorter sorter;
    GLfloat points[numP * 3]{};
    GLfloat pointColors[numP * 4]{};
    GLuint vertArrObj = 0, vertBuffObj = 0, colorBuffObj = 0;
};
