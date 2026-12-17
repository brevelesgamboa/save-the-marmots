#pragma once

#include <cstdint>
#include <vector>
#include <glad/glad.h>
#include <glm/glm.hpp>

#include "SceneTypes.h"

struct TerrainCrater
{
    glm::vec2 center{0.0f};
    float radius = 26.0f;
    float depth = 12.0f;
    float rimHeight = 3.0f;
};

class Terrain
{
public:
    ~Terrain();

    // Generate heightfield vertices, smooth normals, and UVs over [-halfExtent, halfExtent].
    void generate(std::uint32_t seed, const std::vector<FlatZone> &flatZones,
                  float halfExtent = 480.0f, int gridResolution = 320,
                  float hillScale = 1.0f,
                  const std::vector<TerrainCrater> &craters = {});
    // Generate a compact camera-tuning playground with escalating climbs, crater bowl, moguls, and valley.
    void generateCameraLab(float halfExtent = 260.0f, int gridResolution = 220);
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
    void buildMeshFromHeights();
    float sampleVertexHeight(int col, int row) const;
    void sampleCell(float x, float z, float &u, float &v,
                    float &h00, float &h01, float &h10, float &h11) const;
};
