#pragma once

#include <cstdint>
#include <vector>
#include <glad/glad.h>
#include <glm/glm.hpp>

#include "SceneTypes.h"

class Terrain
{
public:
    ~Terrain();

    // Generate heightfield vertices, smooth normals, and UVs over [-halfExtent, halfExtent].
    void generate(std::uint32_t seed, const std::vector<FlatZone> &flatZones,
                  float halfExtent = 480.0f, int gridResolution = 320);
    void gpuSetup();
    void draw() const;

    // Sample the rendered terrain triangles directly at (x, z).
    float heightAt(float x, float z) const;
    glm::vec3 normalAt(float x, float z) const;
    float getHalfExtent() const { return halfExtent; }

private:
    float halfExtent = 480.0f;
    int gridResolution = 320;
    float cellSize = 2.0f;

    std::vector<float> heights;
    std::vector<float> positions;
    std::vector<float> normals;
    std::vector<float> texcoords;
    std::vector<unsigned int> indices;

    GLuint vao = 0;
    GLuint posVBO = 0;
    GLuint norVBO = 0;
    GLuint texVBO = 0;
    GLuint ebo = 0;

    void releaseGPU();
    float sampleVertexHeight(int col, int row) const;
    void sampleCell(float x, float z, float &u, float &v,
                    float &h00, float &h01, float &h10, float &h11) const;
};
