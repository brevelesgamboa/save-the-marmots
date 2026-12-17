#include "Terrain.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <random>

namespace
{
float fade(float t)
{
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

float smoothstep(float edge0, float edge1, float value)
{
    if (edge1 <= edge0) return value >= edge1 ? 1.0f : 0.0f;
    float t = glm::clamp((value - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

class SeededNoise2D
{
public:
    explicit SeededNoise2D(std::uint32_t seed)
    {
        std::array<int, 256> base;
        std::iota(base.begin(), base.end(), 0);
        std::mt19937 rng(seed);
        std::shuffle(base.begin(), base.end(), rng);
        for (int i = 0; i < 256; ++i) {
            perm[i] = base[i];
            perm[i + 256] = base[i];
        }
    }

    float sample(float x, float z) const
    {
        int xi = static_cast<int>(std::floor(x));
        int zi = static_cast<int>(std::floor(z));
        float xf = x - static_cast<float>(xi);
        float zf = z - static_cast<float>(zi);

        int ix = xi & 255;
        int iz = zi & 255;
        float u = fade(xf);
        float v = fade(zf);

        float v00 = hashToUnit(ix, iz);
        float v10 = hashToUnit(ix + 1, iz);
        float v01 = hashToUnit(ix, iz + 1);
        float v11 = hashToUnit(ix + 1, iz + 1);

        float x0 = glm::mix(v00, v10, u);
        float x1 = glm::mix(v01, v11, u);
        return glm::mix(x0, x1, v);
    }

    float fbm(float x, float z) const
    {
        float sum = 0.0f;
        sum += 0.65f * sample(x * 0.012f, z * 0.012f);
        sum += 0.25f * sample(x * 0.026f + 17.3f, z * 0.026f - 9.1f);
        sum += 0.10f * sample(x * 0.052f - 4.7f, z * 0.052f + 23.5f);
        return sum;
    }

private:
    std::array<int, 512> perm{};

    float hashToUnit(int x, int z) const
    {
        int h = perm[(perm[x & 255] + z) & 255];
        return (static_cast<float>(h) / 127.5f) - 1.0f;
    }
};
}

Terrain::~Terrain()
{
    releaseGPU();
}

void Terrain::releaseGPU()
{
    if (posVBO) glDeleteBuffers(1, &posVBO);
    if (norVBO) glDeleteBuffers(1, &norVBO);
    if (texVBO) glDeleteBuffers(1, &texVBO);
    if (ebo) glDeleteBuffers(1, &ebo);
    if (vao) glDeleteVertexArrays(1, &vao);
    vao = posVBO = norVBO = texVBO = ebo = 0;
}

float Terrain::sampleVertexHeight(int col, int row) const
{
    int stride = gridResolution + 1;
    return heights[static_cast<std::size_t>(row) * stride + col];
}

void Terrain::generate(std::uint32_t seed, const std::vector<FlatZone> &flatZones,
                       float extent, int resolution, float hillScale,
                       const std::vector<TerrainCrater> &craters)
{
    halfExtent = extent;
    gridResolution = std::max(resolution, 4);
    cellSize = (2.0f * halfExtent) / static_cast<float>(gridResolution);

    const int stride = gridResolution + 1;
    const std::size_t vertexCount = static_cast<std::size_t>(stride) * stride;

    heights.assign(vertexCount, 0.0f);
    positions.assign(vertexCount * 3, 0.0f);
    normals.assign(vertexCount * 3, 0.0f);
    texcoords.assign(vertexCount * 2, 0.0f);
    indices.clear();
    indices.reserve(static_cast<std::size_t>(gridResolution) * gridResolution * 6);

    SeededNoise2D noise(seed);

    for (int row = 0; row < stride; ++row) {
        float z = -halfExtent + static_cast<float>(row) * cellSize;
        for (int col = 0; col < stride; ++col) {
            float x = -halfExtent + static_cast<float>(col) * cellSize;

            // Scale hill relief (gentle in Normal, steeper in Hard, comically big in Very Hard).
            float rawHeight = noise.fbm(x, z) * (9.0f * hillScale) + 3.5f * hillScale;
            if (hillScale > 1.05f) {
                rawHeight += noise.sample(x * 0.032f + 11.4f, z * 0.032f - 6.8f) * 3.5f * (hillScale - 1.0f);
            }
            float edgeDist = std::max(std::abs(x), std::abs(z));
            rawHeight += (12.0f * std::min(hillScale, 2.4f)) * smoothstep(320.0f, halfExtent, edgeDist);

            // Carve large terrain crater divots with raised Gaussian rims across open hills.
            // Smoothstep dips the center bowl down while exp(-d^2) pushes a ring rim up around radius.
            for (const auto &c : craters) {
                float dx = x - c.center.x;
                float dz = z - c.center.y;
                float dist = std::sqrt(dx * dx + dz * dz);
                if (dist < c.radius * 1.6f) {
                    float bowl = 1.0f - smoothstep(0.0f, c.radius, dist);
                    rawHeight -= c.depth * bowl;
                    float rimDelta = (dist - c.radius) / std::max(c.radius * 0.24f, 1.0f);
                    rawHeight += c.rimHeight * std::exp(-rimDelta * rimDelta);
                }
            }

            // Smoothly blend down to flat zones (spawn, factory, streets, building pads).
            // Take the smallest blendWeight across all zones so overlapping zones stay completely level.
            float blendWeight = 1.0f;
            float flatHeight = 0.0f;
            for (const auto &zone : flatZones) {
                float dx = std::max(std::max(zone.minXZ.x - x, 0.0f), x - zone.maxXZ.x);
                float dz = std::max(std::max(zone.minXZ.y - z, 0.0f), z - zone.maxXZ.y);
                float dist = std::sqrt(dx * dx + dz * dz);
                float w = smoothstep(0.0f, zone.blendMargin, dist);
                if (w < blendWeight) {
                    blendWeight = w;
                    flatHeight = zone.targetHeight;
                }
            }

            float y = glm::mix(flatHeight, rawHeight, blendWeight);
            heights[static_cast<std::size_t>(row) * stride + col] = y;
        }
    }
    buildMeshFromHeights();
}

void Terrain::generateCameraLab(float extent, int resolution)
{
    halfExtent = extent;
    gridResolution = std::max(resolution, 4);
    cellSize = (2.0f * halfExtent) / static_cast<float>(gridResolution);

    auto smoothRamp = [](float from, float to, float v) {
        if (std::abs(to - from) < 0.0001f) return 0.0f;
        float t = glm::clamp((v - from) / (to - from), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };

    const int stride = gridResolution + 1;
    heights.assign(static_cast<std::size_t>(stride) * stride, 0.0f);

    for (int row = 0; row < stride; ++row) {
        float z = -halfExtent + static_cast<float>(row) * cellSize;
        for (int col = 0; col < stride; ++col) {
            float x = -halfExtent + static_cast<float>(col) * cellSize;
            float y = 0.0f;

            // North lane (-Z): moderate 17 deg climb -> plateau -> steep 31 deg Very Hard mountain.
            float northMask = smoothRamp(46.0f, 20.0f, std::abs(x));
            if (z < -20.0f && northMask > 0.0f) {
                float ramp1 = 14.0f * smoothRamp(-20.0f, -68.0f, z);
                float ramp2 = 40.0f * smoothRamp(-96.0f, -172.0f, z);
                float backSlope = 22.0f * smoothRamp(-206.0f, -245.0f, z);
                y += northMask * (ramp1 + ramp2 - backSlope);
            }

            // South lane (+Z): deep valley drop and steep climb back out.
            if (z > 22.0f && northMask > 0.0f) {
                float drop = 20.0f * smoothRamp(22.0f, 102.0f, z);
                float exitClimb = 20.0f * smoothRamp(134.0f, 204.0f, z);
                y += northMask * (-drop + exitClimb);
            }

            // West lane (-X): smooth deep bowl crater (-16 depth, +4.5 rim) centered at (-95, 0).
            float dxC = x - (-95.0f);
            float dzC = z;
            float distC = std::sqrt(dxC * dxC + dzC * dzC);
            if (distC < 54.4f) {
                float bowl = 1.0f - smoothRamp(0.0f, 34.0f, distC);
                float rimDelta = (distC - 34.0f) / 8.2f;
                float rim = 4.5f * std::exp(-rimDelta * rimDelta);
                y += smoothRamp(-26.0f, -44.0f, x) * (-16.0f * bowl + rim);
            }

            // East lane (+X): rolling hills/moguls across Very Hard crest-to-valley amplitudes.
            float eastMask = smoothRamp(52.0f, 24.0f, std::abs(z)) * smoothRamp(24.0f, 52.0f, x);
            if (eastMask > 0.0f) {
                y += eastMask * (8.5f + 8.5f * std::sin((x - 52.0f) * 0.09f));
            }

            // Outer boundary lip past +-220 so edges read cleanly.
            float edgeDist = std::max(std::abs(x), std::abs(z));
            y += 10.0f * smoothRamp(220.0f, halfExtent, edgeDist);

            heights[static_cast<std::size_t>(row) * stride + col] = y;
        }
    }
    buildMeshFromHeights();
}

void Terrain::buildMeshFromHeights()
{
    const int stride = gridResolution + 1;
    const std::size_t vertexCount = static_cast<std::size_t>(stride) * stride;
    positions.assign(vertexCount * 3, 0.0f);
    normals.assign(vertexCount * 3, 0.0f);
    texcoords.assign(vertexCount * 2, 0.0f);
    indices.clear();
    indices.reserve(static_cast<std::size_t>(gridResolution) * gridResolution * 6);

    for (int row = 0; row < stride; ++row) {
        float z = -halfExtent + static_cast<float>(row) * cellSize;
        for (int col = 0; col < stride; ++col) {
            float x = -halfExtent + static_cast<float>(col) * cellSize;
            std::size_t idx = static_cast<std::size_t>(row) * stride + col;
            positions[idx * 3 + 0] = x;
            positions[idx * 3 + 1] = heights[idx];
            positions[idx * 3 + 2] = z;
            // Match the original 4-unit moon dust tile scale across the map.
            texcoords[idx * 2 + 0] = (x + halfExtent) * 0.25f;
            texcoords[idx * 2 + 1] = (z + halfExtent) * 0.25f;
        }
    }

    // Build CCW triangles (viewed from +Y) and accumulate area-weighted vertex normals.
    for (int row = 0; row < gridResolution; ++row) {
        for (int col = 0; col < gridResolution; ++col) {
            unsigned int v00 = static_cast<unsigned int>(row * stride + col);
            unsigned int v01 = static_cast<unsigned int>((row + 1) * stride + col);
            unsigned int v10 = static_cast<unsigned int>(row * stride + (col + 1));
            unsigned int v11 = static_cast<unsigned int>((row + 1) * stride + (col + 1));

            const unsigned int tris[2][3] = {
                {v00, v01, v11},
                {v00, v11, v10}
            };
            for (int t = 0; t < 2; ++t) {
                unsigned int i0 = tris[t][0], i1 = tris[t][1], i2 = tris[t][2];
                indices.push_back(i0);
                indices.push_back(i1);
                indices.push_back(i2);

                glm::vec3 p0(positions[i0 * 3], positions[i0 * 3 + 1], positions[i0 * 3 + 2]);
                glm::vec3 p1(positions[i1 * 3], positions[i1 * 3 + 1], positions[i1 * 3 + 2]);
                glm::vec3 p2(positions[i2 * 3], positions[i2 * 3 + 1], positions[i2 * 3 + 2]);
                glm::vec3 faceNormal = glm::cross(p1 - p0, p2 - p0);

                for (unsigned int vi : {i0, i1, i2}) {
                    normals[vi * 3 + 0] += faceNormal.x;
                    normals[vi * 3 + 1] += faceNormal.y;
                    normals[vi * 3 + 2] += faceNormal.z;
                }
            }
        }
    }

    for (std::size_t v = 0; v < vertexCount; ++v) {
        glm::vec3 n(normals[v * 3], normals[v * 3 + 1], normals[v * 3 + 2]);
        float len = glm::length(n);
        n = len > 0.000001f ? (n / len) : glm::vec3(0.0f, 1.0f, 0.0f);
        normals[v * 3 + 0] = n.x;
        normals[v * 3 + 1] = n.y;
        normals[v * 3 + 2] = n.z;
    }
}

void Terrain::gpuSetup()
{
    releaseGPU();

    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    glGenBuffers(1, &posVBO);
    glBindBuffer(GL_ARRAY_BUFFER, posVBO);
    glBufferData(GL_ARRAY_BUFFER, positions.size() * sizeof(float), positions.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);

    glGenBuffers(1, &norVBO);
    glBindBuffer(GL_ARRAY_BUFFER, norVBO);
    glBufferData(GL_ARRAY_BUFFER, normals.size() * sizeof(float), normals.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, nullptr);

    glGenBuffers(1, &texVBO);
    glBindBuffer(GL_ARRAY_BUFFER, texVBO);
    glBufferData(GL_ARRAY_BUFFER, texcoords.size() * sizeof(float), texcoords.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 0, nullptr);

    glGenBuffers(1, &ebo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Terrain::draw() const
{
    if (!vao || indices.empty()) return;
    glBindVertexArray(vao);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(indices.size()), GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

void Terrain::sampleCell(float x, float z, float &u, float &v,
                         float &h00, float &h01, float &h10, float &h11) const
{
    float cx = glm::clamp(x, -halfExtent, halfExtent);
    float cz = glm::clamp(z, -halfExtent, halfExtent);
    float fx = (cx + halfExtent) / cellSize;
    float fz = (cz + halfExtent) / cellSize;

    int col = glm::clamp(static_cast<int>(std::floor(fx)), 0, gridResolution - 1);
    int row = glm::clamp(static_cast<int>(std::floor(fz)), 0, gridResolution - 1);
    u = glm::clamp(fx - static_cast<float>(col), 0.0f, 1.0f);
    v = glm::clamp(fz - static_cast<float>(row), 0.0f, 1.0f);

    h00 = sampleVertexHeight(col, row);
    h01 = sampleVertexHeight(col, row + 1);
    h10 = sampleVertexHeight(col + 1, row);
    h11 = sampleVertexHeight(col + 1, row + 1);
}

float Terrain::heightAt(float x, float z) const
{
    if (heights.empty()) return 0.0f;

    float u, v, h00, h01, h10, h11;
    sampleCell(x, z, u, v, h00, h01, h10, h11);

    // Each grid quad splits along the u == v diagonal when building triangles in buildMeshFromHeights().
    // Use the exact same triangle split with barycentric weights so physics height matches the rendered mesh.
    if (u >= v) {
        return (1.0f - u) * h00 + v * h11 + (u - v) * h10;
    }
    return (1.0f - v) * h00 + (v - u) * h01 + u * h11;
}

glm::vec3 Terrain::normalAt(float x, float z) const
{
    if (heights.empty()) return glm::vec3(0.0f, 1.0f, 0.0f);

    float u, v, h00, h01, h10, h11;
    sampleCell(x, z, u, v, h00, h01, h10, h11);

    if (u >= v) {
        glm::vec3 edge1(cellSize, h11 - h00, cellSize);
        glm::vec3 edge2(cellSize, h10 - h00, 0.0f);
        return glm::normalize(glm::cross(edge1, edge2));
    }
    glm::vec3 edge1(0.0f, h01 - h00, cellSize);
    glm::vec3 edge2(cellSize, h11 - h00, cellSize);
    return glm::normalize(glm::cross(edge1, edge2));
}
