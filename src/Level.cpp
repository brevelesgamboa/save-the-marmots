#include "Level.h"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

namespace
{
constexpr float pi = 3.14159265f;
}

glm::vec2 DistrictTransform::point(float lx, float lz) const
{
    int q = ((quarterTurns % 4) + 4) % 4;
    switch (q) {
        case 0: return origin + glm::vec2(lx, lz);
        case 1: return origin + glm::vec2(lz, -lx);
        case 2: return origin + glm::vec2(-lx, -lz);
        default: return origin + glm::vec2(-lz, lx);
    }
}

glm::vec3 DistrictTransform::point3(float lx, float y, float lz) const
{
    glm::vec2 xz = point(lx, lz);
    return glm::vec3(xz.x, y, xz.y);
}

glm::vec3 DistrictTransform::size(float sx, float sy, float sz) const
{
    if ((quarterTurns & 1) != 0) {
        return glm::vec3(sz, sy, sx);
    }
    return glm::vec3(sx, sy, sz);
}

float DistrictTransform::yawDegrees(float localYaw) const
{
    return localYaw + static_cast<float>(quarterTurns) * 90.0f;
}

void DistrictTransform::mapBox(const glm::vec2 &localMin, const glm::vec2 &localMax,
                               glm::vec2 &worldMin, glm::vec2 &worldMax) const
{
    glm::vec2 a = point(localMin.x, localMin.y);
    glm::vec2 b = point(localMax.x, localMax.y);
    worldMin = glm::min(a, b);
    worldMax = glm::max(a, b);
}

std::vector<DistrictSpec> Level::districtLayout()
{
    // Original North-facing district + identical 90-degree East-facing copy.
    return {
        {{glm::vec2(-115.0f, -75.0f), 0}, true, false, 0u, 0.0f},
        {{glm::vec2(60.0f, 130.0f), 3}, false, true, 10u, 0.35f}
    };
}

std::vector<glm::vec2> Level::rocketCorners()
{
    // Two currently open corners: North-East and South-West.
    return {
        glm::vec2(210.0f, -210.0f),
        glm::vec2(-210.0f, 210.0f)
    };
}

std::vector<FlatZone> Level::collectFlatZones() const
{
    std::vector<FlatZone> zones = {
        // Central spawn hub & connecting highway between the North and East districts.
        {glm::vec2(-87.0f, -35.0f), glm::vec2(-61.0f, 143.0f), 0.0f, 16.0f},
        {glm::vec2(-69.0f, 117.0f), glm::vec2(20.0f, 143.0f), 0.0f, 16.0f}
    };
    for (const auto &corner : rocketCorners()) {
        zones.push_back({corner - glm::vec2(38.0f), corner + glm::vec2(38.0f), 0.0f, 16.0f});
    }
    // Keep the two open-hill boost pad approaches level.
    zones.push_back({glm::vec2(104.0f, -116.0f), glm::vec2(116.0f, -104.0f), 0.0f, 10.0f});
    zones.push_back({glm::vec2(-141.0f, 139.0f), glm::vec2(-129.0f, 151.0f), 0.0f, 10.0f});

    struct LocalZoneDef {
        glm::vec2 minXZ;
        glm::vec2 maxXZ;
        float margin;
    };
    const LocalZoneDef localZones[] = {
        {glm::vec2(-128.0f, -198.0f), glm::vec2(128.0f, -34.0f), 18.0f},
        {glm::vec2(-54.0f, -38.0f), glm::vec2(54.0f, 48.0f), 16.0f},
        {glm::vec2(74.0f, -16.0f), glm::vec2(136.0f, 46.0f), 14.0f}
    };

    for (const auto &spec : districtLayout()) {
        for (const auto &lz : localZones) {
            glm::vec2 minW, maxW;
            spec.transform.mapBox(lz.minXZ, lz.maxXZ, minW, maxW);
            zones.push_back({minW, maxW, 0.0f, lz.margin});
        }
    }
    return zones;
}

void Level::addBuilding(const glm::vec3 &center, const glm::vec3 &size,
                        Material material, CollisionSystem &collision, bool solid)
{
    buildings.push_back({center, size, material, solid});
    if (solid) {
        collision.addBox(center - size * 0.5f, center + size * 0.5f);
    }
}

void Level::addLocalBox(const DistrictTransform &tx, float lx, float y, float lz,
                        float sx, float sy, float sz, Material material,
                        CollisionSystem &collision, bool solid)
{
    addBuilding(tx.point3(lx, y, lz), tx.size(sx, sy, sz), material, collision, solid);
}

float Level::addTier(float x, float z, float baseY, float width, float height,
                     float depth, Material material, CollisionSystem &collision)
{
    glm::vec3 size(width, height, depth);
    glm::vec3 center(x, baseY + height * 0.5f, z);
    addBuilding(center, size, material, collision);
    return baseY + height;
}

void Level::addCityBlock(const DistrictTransform &tx, float lx, float lz,
                         float baseW, float baseD, float baseH,
                         float roofW, float roofD, float roofH,
                         Material baseMat, Material roofMat,
                         const Terrain &terrain, CollisionSystem &collision)
{
    glm::vec2 pos = tx.point(lx, lz);
    glm::vec3 baseSize = tx.size(baseW, baseH, baseD);
    glm::vec3 roofSize = tx.size(roofW, roofH, roofD);
    float groundY = terrain.heightAt(pos.x, pos.y);
    float baseRoof = addTier(pos.x, pos.y, groundY, baseSize.x, baseH, baseSize.z,
                             baseMat, collision);
    addTier(pos.x, pos.y, baseRoof, roofSize.x, roofH, roofSize.z, roofMat, collision);
}

void Level::addDistrictRoads(const DistrictSpec &spec, CollisionSystem &collision)
{
    const DistrictTransform &tx = spec.transform;

    // Pink placeholder floor for the city zone and roads around factory/entrance.
    addLocalBox(tx, 0.0f, 0.01f, -115.0f, 248.0f, 0.02f, 158.0f, ROAD, collision, false);
    addLocalBox(tx, -44.0f, 0.01f, -5.0f, 12.0f, 0.02f, 62.0f, ROAD, collision, false);
    addLocalBox(tx, 44.0f, 0.01f, -5.0f, 12.0f, 0.02f, 62.0f, ROAD, collision, false);
    addLocalBox(tx, 0.0f, 0.01f, 35.0f, 100.0f, 0.02f, 18.0f, ROAD, collision, false);

    // Non-overlapping dark asphalt avenues and cross streets on top of the pink city floor.
    auto addStreet = [&](float minX, float minZ, float maxX, float maxZ) {
        addLocalBox(tx, 0.5f * (minX + maxX), 0.028f, 0.5f * (minZ + maxZ),
                    maxX - minX, 0.016f, maxZ - minZ, TRACK, collision, false);
    };

    // Three cross streets spanning the city width.
    addStreet(-122.0f, -68.0f, 122.0f, -50.0f);
    addStreet(-122.0f, -118.0f, 122.0f, -96.0f);
    addStreet(-122.0f, -168.0f, 122.0f, -146.0f);

    // Perpendicular street segments placed cleanly between the cross streets.
    const float nsStrips[][2] = {
        {-122.0f, -102.0f},
        {-68.0f, -40.0f},
        {-14.0f, 14.0f},
        {40.0f, 68.0f},
        {102.0f, 122.0f}
    };
    const float zGaps[][2] = {
        {-96.0f, -68.0f},
        {-146.0f, -118.0f},
        {-192.0f, -168.0f}
    };
    for (const auto &zRange : zGaps) {
        for (int i = 0; i < 5; ++i) {
            if (zRange[0] < -170.0f && i == 2) continue;
            addStreet(nsStrips[i][0], zRange[0], nsStrips[i][1], zRange[1]);
        }
    }
    addStreet(-50.0f, -50.0f, -38.0f, -36.0f);
    addStreet(38.0f, -50.0f, 50.0f, -36.0f);

    // Outer boundary curbs marking the flat-zone edge while leaving road junctions open.
    addLocalBox(tx, 0.0f, 0.05f, -194.0f, 248.0f, 0.06f, 0.5f, PAD, collision, false);
    addLocalBox(tx, -124.0f, 0.05f, -115.0f, 0.5f, 0.06f, 158.0f, PAD, collision, false);
    addLocalBox(tx, 124.0f, 0.05f, -115.0f, 0.5f, 0.06f, 158.0f, PAD, collision, false);
    addLocalBox(tx, -87.0f, 0.05f, -36.0f, 74.0f, 0.06f, 0.5f, PAD, collision, false);
    addLocalBox(tx, 87.0f, 0.05f, -36.0f, 74.0f, 0.06f, 0.5f, PAD, collision, false);
    addLocalBox(tx, -50.0f, 0.05f, 4.0f, 0.5f, 0.06f, 80.0f, PAD, collision, false);
    addLocalBox(tx, 50.0f, 0.05f, 4.0f, 0.5f, 0.06f, 80.0f, PAD, collision, false);

    if (spec.cutRightSideCurb) {
        // Leave X in [-83, -65] open where the hub highway joins at lz = 44.
        addLocalBox(tx, -9.0f, 0.05f, 44.0f, 82.0f, 0.06f, 0.5f, PAD, collision, false);
    } else if (spec.cutSouthCenterCurb) {
        // Leave center 18-unit opening at lz = 44 where the East connector joins.
        addLocalBox(tx, -29.5f, 0.05f, 44.0f, 41.0f, 0.06f, 0.5f, PAD, collision, false);
        addLocalBox(tx, 29.5f, 0.05f, 44.0f, 41.0f, 0.06f, 0.5f, PAD, collision, false);
    } else {
        addLocalBox(tx, 0.0f, 0.05f, 44.0f, 100.0f, 0.06f, 0.5f, PAD, collision, false);
    }
}

void Level::addHubRoads(CollisionSystem &collision)
{
    // North-south hub boulevard connecting District 1 (Z = -31) to East connector (Z = +139).
    addBuilding(glm::vec3(-74.0f, 0.01f, 54.0f), glm::vec3(18.0f, 0.02f, 170.0f),
                ROAD, collision, false);
    // East-west connector leading straight into District 2's rotated entrance (X = +16).
    addBuilding(glm::vec3(-24.5f, 0.01f, 130.0f), glm::vec3(81.0f, 0.02f, 18.0f),
                ROAD, collision, false);

    // Matching outer curbs along the hub highway.
    addBuilding(glm::vec3(-83.0f, 0.05f, 54.0f), glm::vec3(0.5f, 0.06f, 170.0f),
                PAD, collision, false);
    addBuilding(glm::vec3(-65.0f, 0.05f, 45.0f), glm::vec3(0.5f, 0.06f, 152.0f),
                PAD, collision, false);
    addBuilding(glm::vec3(-74.0f, 0.05f, 139.0f), glm::vec3(18.0f, 0.06f, 0.5f),
                PAD, collision, false);
    addBuilding(glm::vec3(-24.5f, 0.05f, 121.0f), glm::vec3(81.0f, 0.06f, 0.5f),
                PAD, collision, false);
    addBuilding(glm::vec3(-24.5f, 0.05f, 139.0f), glm::vec3(81.0f, 0.06f, 0.5f),
                PAD, collision, false);
}

void Level::addRocketPad(float x, float z, float yawDeg,
                         const Terrain &terrain, CollisionSystem &collision)
{
    float baseY = terrain.heightAt(x, z);
    addBuilding(glm::vec3(x, baseY + 0.01f, z), glm::vec3(62.0f, 0.02f, 62.0f),
                ROAD, collision, false);
    addBuilding(glm::vec3(x, baseY + 0.028f, z), glm::vec3(48.0f, 0.016f, 48.0f),
                TRACK, collision, false);
    addBuilding(glm::vec3(x, baseY + 0.175f, z), glm::vec3(10.0f, 0.35f, 10.0f),
                PAD, collision, true);
    addBuilding(glm::vec3(x - 31.0f, baseY + 0.05f, z), glm::vec3(0.5f, 0.06f, 62.0f),
                PAD, collision, false);
    addBuilding(glm::vec3(x + 31.0f, baseY + 0.05f, z), glm::vec3(0.5f, 0.06f, 62.0f),
                PAD, collision, false);
    addBuilding(glm::vec3(x, baseY + 0.05f, z - 31.0f), glm::vec3(62.0f, 0.06f, 0.5f),
                PAD, collision, false);
    addBuilding(glm::vec3(x, baseY + 0.05f, z + 31.0f), glm::vec3(62.0f, 0.06f, 0.5f),
                PAD, collision, false);

    rockets.push_back({glm::vec3(x, baseY + 0.35f, z), glm::vec3(1.5f), yawDeg});
    collision.addBox(glm::vec3(x - 2.6f, baseY, z - 2.6f),
                     glm::vec3(x + 2.6f, baseY + 23.0f, z + 2.6f));
}

void Level::addBoostPad(float x, float z, const Terrain &terrain, CollisionSystem &collision)
{
    float baseY = surfaceHeightAt(glm::vec3(x, 0.0f, z), terrain);
    addBuilding(glm::vec3(x, baseY + 0.05f, z), glm::vec3(6.6f, 0.06f, 6.6f),
                TRACK, collision, false);
    addBuilding(glm::vec3(x, baseY + 0.09f, z), glm::vec3(5.4f, 0.08f, 5.4f),
                BOOST_PAD, collision, false);
    boostPads.emplace_back(x, baseY, z);
}

OrientedBox Level::addRock(const glm::vec3 &groundOffsetPos, const glm::vec3 &size, float yaw,
                           const AABB &rockLocalBounds,
                           const std::vector<glm::vec3> &rockTriangles,
                           const Terrain &terrain, CollisionSystem &collision)
{
    glm::vec3 position = groundOffsetPos;
    position.y = terrain.heightAt(position.x, position.z) + groundOffsetPos.y;
    rocks.push_back({position, size, yaw});

    // Outer bounds are used for robot steering; car/camera use the rock mesh triangles.
    OrientedBox bounds = OrientedBox::fromLocalBounds(
        rockLocalBounds, position, glm::radians(yaw), size);
    glm::mat4 model = glm::translate(glm::mat4(1.0f), position) *
                      glm::rotate(glm::mat4(1.0f), glm::radians(yaw), glm::vec3(0, 1, 0)) *
                      glm::scale(glm::mat4(1.0f), size);
    collision.meshColliders.emplace_back(rockTriangles, model);
    rockObstacles.push_back({bounds.center, glm::length(bounds.halfExtents)});
    return bounds;
}

void Level::addFactory(const DistrictTransform &tx, float localX, float localZ,
                       const AABB &rockLocalBounds,
                       const std::vector<glm::vec3> &rockTriangles,
                       const Terrain &terrain, CollisionSystem &collision)
{
    glm::vec2 center = tx.point(localX, localZ);
    float baseY = terrain.heightAt(center.x, center.y);

    // Yard floor and border strips (non-solid so camera and car stay free).
    addLocalBox(tx, localX, baseY + 0.02f, localZ, 76.0f, 0.04f, 62.0f, TRACK, collision, false);
    addLocalBox(tx, localX - 37.5f, baseY + 0.07f, localZ, 0.3f, 0.06f, 62.0f, PAD, collision, false);
    addLocalBox(tx, localX + 37.5f, baseY + 0.07f, localZ, 0.3f, 0.06f, 62.0f, PAD, collision, false);
    addLocalBox(tx, localX, baseY + 0.07f, localZ - 30.5f, 75.0f, 0.06f, 0.3f, PAD, collision, false);
    addLocalBox(tx, localX, baseY + 0.07f, localZ + 30.5f, 75.0f, 0.06f, 0.3f, PAD, collision, false);

    // Factory shed, roof, door, and chimneys use dedicated industrial textures/materials.
    addLocalBox(tx, localX, baseY + 5.0f, localZ - 39.0f, 30.0f, 10.0f, 12.0f, FACTORY_WALL, collision, true);
    addLocalBox(tx, localX, baseY + 10.4f, localZ - 39.0f, 32.0f, 0.8f, 14.0f, FACTORY_ROOF, collision, true);
    addLocalBox(tx, localX, baseY + 3.0f, localZ - 32.8f, 10.0f, 6.0f, 0.2f, FACTORY_DOOR, collision, false);
    addLocalBox(tx, localX - 10.0f, baseY + 14.0f, localZ - 41.0f, 3.0f, 8.0f, 3.0f, FACTORY_CHIMNEY, collision, true);
    addLocalBox(tx, localX + 10.0f, baseY + 14.0f, localZ - 41.0f, 3.0f, 8.0f, 3.0f, FACTORY_CHIMNEY, collision, true);

    // Four yard rocks for the factory robot flock.
    const glm::vec3 offsets[] = {
        {localX - 18.0f, 3.0f, localZ - 11.0f},
        {localX + 18.0f, 3.0f, localZ - 11.0f},
        {localX - 18.0f, 3.0f, localZ + 13.0f},
        {localX + 18.0f, 3.0f, localZ + 13.0f}
    };
    for (const glm::vec3 &pos : offsets) {
        addRock(tx.point3(pos.x, pos.y, pos.z), glm::vec3(3.6f, 3.0f, 3.4f),
                tx.yawDegrees(0.0f), rockLocalBounds, rockTriangles, terrain, collision);
    }
}

void Level::addCrater(const DistrictTransform &tx, float localX, float localZ,
                      const AABB &rockLocalBounds,
                      const std::vector<glm::vec3> &rockTriangles,
                      const Terrain &terrain, CollisionSystem &collision)
{
    glm::vec2 center = tx.point(localX, localZ);
    float baseY = terrain.heightAt(center.x, center.y);
    addLocalBox(tx, localX, baseY, localZ, 36.0f, 0.15f, 36.0f, ROCK, collision);
    addRock(tx.point3(localX, 2.0f, localZ), glm::vec3(7.0f, 4.5f, 6.0f),
            tx.yawDegrees(15.0f), rockLocalBounds, rockTriangles, terrain, collision);

    for (int i = 0; i < 8; ++i) {
        float angle = i * (2.0f * pi / 8.0f);
        float lx = localX + 25.0f * std::cos(angle);
        float lz = localZ + 25.0f * std::sin(angle);
        addRock(tx.point3(lx, 1.0f, lz), glm::vec3(3.5f, 2.2f, 3.2f),
                tx.yawDegrees(glm::degrees(angle)), rockLocalBounds, rockTriangles,
                terrain, collision);
    }
}

void Level::addDistrict(const DistrictSpec &spec,
                        const AABB &rockLocalBounds,
                        const std::vector<glm::vec3> &rockTriangles,
                        const Terrain &terrain, CollisionSystem &collision)
{
    const DistrictTransform &tx = spec.transform;
    addDistrictRoads(spec, collision);

    struct BlockDef {
        float x, z, baseW, baseD, baseH, roofW, roofD, roofH;
        Material baseMat, roofMat;
    };
    const BlockDef cityBlocks[] = {
        {-85.0f, -82.0f, 26.0f, 22.0f, 30.0f, 18.0f, 14.0f, 6.0f, BUILDING_WHITE, BUILDING_BLUE},
        {-27.0f, -82.0f, 20.0f, 20.0f, 22.0f, 14.0f, 14.0f, 5.0f, BUILDING_DARK, BUILDING_BLUE},
        {27.0f, -82.0f, 20.0f, 20.0f, 34.0f, 14.0f, 14.0f, 6.0f, BUILDING_WHITE, BUILDING_BLUE},
        {85.0f, -82.0f, 26.0f, 22.0f, 26.0f, 18.0f, 14.0f, 6.0f, BUILDING_DARK, BUILDING_BLUE},

        {-85.0f, -132.0f, 26.0f, 22.0f, 40.0f, 18.0f, 14.0f, 7.0f, BUILDING_WHITE, BUILDING_BLUE},
        {-27.0f, -132.0f, 20.0f, 20.0f, 26.0f, 14.0f, 14.0f, 5.0f, BUILDING_WHITE, BUILDING_DARK},
        {27.0f, -132.0f, 20.0f, 20.0f, 44.0f, 14.0f, 14.0f, 8.0f, BUILDING_DARK, BUILDING_BLUE},
        {85.0f, -132.0f, 26.0f, 22.0f, 32.0f, 18.0f, 14.0f, 6.0f, BUILDING_WHITE, BUILDING_BLUE},

        {-85.0f, -180.0f, 26.0f, 20.0f, 28.0f, 18.0f, 12.0f, 6.0f, BUILDING_DARK, BUILDING_BLUE},
        {-32.0f, -180.0f, 18.0f, 18.0f, 36.0f, 12.0f, 12.0f, 6.0f, BUILDING_WHITE, BUILDING_BLUE},
        {0.0f, -180.0f, 20.0f, 20.0f, 52.0f, 14.0f, 14.0f, 8.0f, BUILDING_WHITE, BUILDING_BLUE},
        {32.0f, -180.0f, 18.0f, 18.0f, 36.0f, 12.0f, 12.0f, 6.0f, BUILDING_WHITE, BUILDING_BLUE},
        {85.0f, -180.0f, 26.0f, 20.0f, 28.0f, 18.0f, 12.0f, 6.0f, BUILDING_DARK, BUILDING_BLUE}
    };
    for (const auto &b : cityBlocks) {
        addCityBlock(tx, b.x, b.z, b.baseW, b.baseD, b.baseH, b.roofW, b.roofD, b.roofH,
                     b.baseMat, b.roofMat, terrain, collision);
    }

    addCrater(tx, 105.0f, 15.0f, rockLocalBounds, rockTriangles, terrain, collision);

    struct RockDef {
        glm::vec3 offset;
        glm::vec3 size;
        float yaw;
    };
    const RockDef hillRocks[] = {
        {{-68.0f, 1.1f, -5.0f}, {2.8f, 2.0f, 2.5f}, 25.0f},
        {{-78.0f, 1.4f, -18.0f}, {3.6f, 2.8f, 3.2f}, -40.0f},
        {{-100.0f, 0.9f, -6.0f}, {2.4f, 1.8f, 2.2f}, 65.0f},
        {{-72.0f, 1.6f, 22.0f}, {4.2f, 3.0f, 3.8f}, 110.0f},
        {{-90.0f, 1.1f, 32.0f}, {2.8f, 2.0f, 2.6f}, -85.0f},
        {{-120.0f, 2.2f, 12.0f}, {5.5f, 4.2f, 4.8f}, 15.0f},
        {{-140.0f, 1.5f, -15.0f}, {4.0f, 2.8f, 3.4f}, 50.0f},
        {{-130.0f, 1.7f, 38.0f}, {4.5f, 3.2f, 4.0f}, -15.0f}
    };
    for (const auto &r : hillRocks) {
        addRock(tx.point3(r.offset.x, r.offset.y, r.offset.z), r.size,
                tx.yawDegrees(r.yaw), rockLocalBounds, rockTriangles, terrain, collision);
    }

    const RockDef streetJumpRocks[] = {
        {{-54.0f, 0.55f, -82.0f}, {3.4f, 1.35f, 2.3f}, 10.0f},
        {{54.0f, 0.55f, -132.0f}, {3.4f, 1.35f, 2.3f}, -12.0f},
        {{0.0f, 0.55f, -59.0f},   {3.4f, 1.35f, 2.3f}, 85.0f}
    };
    for (const auto &r : streetJumpRocks) {
        addRock(tx.point3(r.offset.x, r.offset.y, r.offset.z), r.size,
                tx.yawDegrees(r.yaw), rockLocalBounds, rockTriangles, terrain, collision);
    }

    addFactory(tx, 0.0f, -5.0f, rockLocalBounds, rockTriangles, terrain, collision);

    auto makeCirclePath = [](float cx, float cz, float radius, float speed,
                             float hoverHeight, float phase) {
        MarmotPath circle;
        circle.speed = speed;
        circle.scale = 1.8f;
        circle.hoverHeight = hoverHeight;
        circle.phase = phase;
        constexpr int points = 8;
        for (int i = 0; i < points; ++i) {
            float ang = static_cast<float>(i) * (2.0f * pi / static_cast<float>(points));
            circle.waypointsXZ.emplace_back(cx + radius * std::cos(ang),
                                            cz + radius * std::sin(ang));
        }
        return circle;
    };

    const MarmotPath localPaths[] = {
        // Circle around each street jump rock so jumping over or sweeping past catches them.
        makeCirclePath(-54.0f, -82.0f, 3.8f, 6.0f, 2.0f, 0.0f),
        makeCirclePath(54.0f, -132.0f, 3.8f, 6.0f, 2.0f, 1.1f),
        makeCirclePath(0.0f, -59.0f, 3.8f, 6.0f, 2.0f, 2.2f),
        {{{0.0f, -82.0f}, {8.0f, -112.0f}, {0.0f, -156.0f}, {-8.0f, -112.0f}},
         8.0f, 1.8f, 1.6f, 2.1f},
        {{{-108.0f, -107.0f}, {0.0f, -113.0f}, {108.0f, -107.0f}, {0.0f, -101.0f}},
         9.0f, 1.8f, 1.6f, 2.8f},
        {{{108.0f, -157.0f}, {0.0f, -163.0f}, {-108.0f, -157.0f}, {0.0f, -151.0f}},
         9.0f, 1.8f, 1.6f, 3.5f},
        {{{-86.0f, 5.0f}, {-110.0f, -24.0f}, {-132.0f, 22.0f}, {-96.0f, 46.0f}},
         7.5f, 1.8f, 1.6f, 5.6f},
        {{{91.0f, 15.0f}, {105.0f, 1.0f}, {119.0f, 15.0f}, {105.0f, 29.0f}},
         7.0f, 1.8f, 1.6f, 6.2f}
    };
    for (const auto &lp : localPaths) {
        MarmotPath wp = lp;
        for (auto &pt : wp.waypointsXZ) {
            pt = tx.point(pt.x, pt.y);
        }
        wp.phase += spec.marmotPhaseOffset;
        marmotPaths.push_back(std::move(wp));
    }

    const RobotGroupConfig localGroups[] = {
        {glm::vec2(-36.0f, -34.0f), glm::vec2(36.0f, 24.0f),
         glm::vec2(-11.0f, 6.0f), glm::vec2(11.0f, 21.0f), true, 18, 4710},
        {glm::vec2(-118.0f, -166.0f), glm::vec2(-16.0f, -54.0f),
         glm::vec2(0.0f), glm::vec2(0.0f), false, 6, 4711},
        {glm::vec2(16.0f, -166.0f), glm::vec2(118.0f, -54.0f),
         glm::vec2(0.0f), glm::vec2(0.0f), false, 6, 4712}
    };
    for (const auto &lg : localGroups) {
        RobotGroupConfig wg = lg;
        tx.mapBox(lg.boundsMin, lg.boundsMax, wg.boundsMin, wg.boundsMax);
        if (lg.hasCustomSpawn) {
            tx.mapBox(lg.spawnMin, lg.spawnMax, wg.spawnMin, wg.spawnMax);
        }
        wg.seed = lg.seed + spec.seedOffset;
        robotGroups.push_back(wg);
    }
}

void Level::build(const AABB &rockLocalBounds,
                  const std::vector<glm::vec3> &rockTriangles,
                  const Terrain &terrain,
                  CollisionSystem &collision)
{
    buildings.clear();
    marmotPaths.clear();
    rocks.clear();
    rockets.clear();
    boostPads.clear();
    rockObstacles.clear();
    robotGroups.clear();
    collision.staticColliders.clear();
    collision.orientedColliders.clear();
    collision.meshColliders.clear();

    // Central connecting highway and shared rescue landing pad.
    addHubRoads(collision);
    float padGround = terrain.heightAt(-74.0f, 50.0f);
    addBuilding(glm::vec3(-74.0f, padGround + 0.2f, 50.0f), glm::vec3(14.0f, 0.4f, 18.0f),
                PAD, collision);
    carSpawnPosition = glm::vec3(-74.0f, surfaceHeightAt(glm::vec3(-74.0f, 0.0f, 50.0f), terrain), 50.0f);
    carSpawnYaw = 0.0f;

    for (const auto &spec : districtLayout()) {
        addDistrict(spec, rockLocalBounds, rockTriangles, terrain, collision);
    }

    // Rockets placed in the two empty corners (NE and SW) with 3 marmots & 3 solo leaders.
    const auto corners = rocketCorners();
    addRocketPad(corners[0].x, corners[0].y, 45.0f, terrain, collision);
    addRocketPad(corners[1].x, corners[1].y, -135.0f, terrain, collision);

    // 3 hovering marmots patrolling around the rockets (2 at NE, 1 at SW).
    marmotPaths.push_back({{{198.0f, -210.0f}, {210.0f, -222.0f}, {222.0f, -210.0f}, {210.0f, -198.0f}},
                           7.5f, 1.8f, 1.6f, 0.5f});
    marmotPaths.push_back({{{232.0f, -210.0f}, {210.0f, -188.0f}, {188.0f, -210.0f}, {210.0f, -232.0f}},
                           8.5f, 1.8f, 1.6f, 2.2f});
    marmotPaths.push_back({{{-226.0f, 210.0f}, {-210.0f, 194.0f}, {-194.0f, 210.0f}, {-210.0f, 226.0f}},
                           8.0f, 1.8f, 1.6f, 1.4f});

    // 3 solo leader robots (count = 1 -> no followers) guarding the rocket pads.
    robotGroups.push_back({glm::vec2(186.0f, -234.0f), glm::vec2(234.0f, -186.0f),
                           glm::vec2(192.0f, -230.0f), glm::vec2(204.0f, -218.0f), true, 1, 4730});
    robotGroups.push_back({glm::vec2(186.0f, -234.0f), glm::vec2(234.0f, -186.0f),
                           glm::vec2(216.0f, -202.0f), glm::vec2(228.0f, -190.0f), true, 1, 4731});
    robotGroups.push_back({glm::vec2(-234.0f, 186.0f), glm::vec2(-186.0f, 234.0f),
                           glm::vec2(-228.0f, 192.0f), glm::vec2(-216.0f, 204.0f), true, 1, 4732});

    // 10 boost pads scattered across the hub, both cities, and rocket approaches.
    const glm::vec2 boostLocations[] = {
        {-74.0f, 15.0f},   // North hub leaving spawn
        {-74.0f, 95.0f},   // South hub straightaway
        {-20.0f, 130.0f},  // East connector into District 2
        {-61.0f, -185.0f}, // District 1 East avenue
        {-169.0f, -185.0f},// District 1 West avenue
        {-115.0f, -182.0f},// District 1 central street
        {170.0f, 76.0f},   // District 2 North avenue
        {170.0f, 184.0f},  // District 2 South avenue
        {110.0f, -110.0f}, // NE rocket approach
        {-135.0f, 145.0f}  // SW rocket approach
    };
    for (const glm::vec2 &p : boostLocations) {
        addBoostPad(p.x, p.y, terrain, collision);
    }
}

float Level::surfaceHeightAt(const glm::vec3 &position, const Terrain &terrain) const
{
    float height = terrain.heightAt(position.x, position.z);
    for (const auto &b : buildings) {
        if (b.scale.y > 0.5f) continue;
        if (std::abs(position.x - b.position.x) <= b.scale.x * 0.5f &&
            std::abs(position.z - b.position.z) <= b.scale.z * 0.5f) {
            height = std::max(height, b.position.y + b.scale.y * 0.5f);
        }
    }
    return height;
}

bool Level::isOnLandingPad(const glm::vec3 &position) const
{
    return std::abs(position.x - carSpawnPosition.x) <= 7.5f &&
           std::abs(position.z - carSpawnPosition.z) <= 9.5f;
}

bool Level::isOnBoostPad(const glm::vec3 &position) const
{
    for (const glm::vec3 &pad : boostPads) {
        if (std::abs(position.x - pad.x) <= 3.3f &&
            std::abs(position.z - pad.z) <= 3.3f &&
            std::abs(position.y - pad.y) <= 2.0f) {
            return true;
        }
    }
    return false;
}
