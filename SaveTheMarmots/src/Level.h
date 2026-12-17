#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>
#include <glm/glm.hpp>

#include "BoidSystem.h"
#include "Collision.h"
#include "SceneTypes.h"
#include "Terrain.h"

struct RobotGroupConfig
{
    glm::vec2 boundsMin;
    glm::vec2 boundsMax;
    glm::vec2 spawnMin;
    glm::vec2 spawnMax;
    bool hasCustomSpawn = false;
    std::size_t count = 6;
    std::uint32_t seed = 4710;
};

struct DistrictTransform
{
    glm::vec2 origin{0.0f};
    // Counter-clockwise 90-degree turns around +Y (0 = North, 1 = West, 2 = South, 3 = East).
    int quarterTurns = 0;

    glm::vec2 point(float lx, float lz) const;
    glm::vec3 point3(float lx, float y, float lz) const;
    glm::vec3 size(float sx, float sy, float sz) const;
    float yawDegrees(float localYaw) const;
    void mapBox(const glm::vec2 &localMin, const glm::vec2 &localMax,
                glm::vec2 &worldMin, glm::vec2 &worldMax) const;
};

struct DistrictSpec
{
    DistrictTransform transform;
    bool cutRightSideCurb = false;
    bool cutSouthCenterCurb = false;
    std::uint32_t seedOffset = 0;
    float marmotPhaseOffset = 0.0f;
};

class Level
{
public:
    std::vector<BuildingInstance> buildings;
    std::vector<MarmotPath> marmotPaths;
    std::vector<PropInstance> rocks;
    std::vector<PropInstance> rockets;
    std::vector<glm::vec3> boostPads;
    std::vector<BoidObstacle> rockObstacles;
    std::vector<RobotGroupConfig> robotGroups;

    glm::vec3 carSpawnPosition{-74.0f, 0.4f, 50.0f};
    float carSpawnYaw = 0.0f;

    // Flat zones keep spawn, hub highway, factories, roads, craters, and city blocks level.
    std::vector<FlatZone> collectFlatZones() const;
    // Large terrain divot craters carved into open hill areas (used in Very Hard).
    std::vector<TerrainCrater> collectTerrainCraters(std::uint32_t worldSeed,
                                                     GameDifficulty difficulty) const;

    // Populate placements and matching colliders grounded to the terrain.
    void build(const AABB &rockLocalBounds,
               const std::vector<glm::vec3> &rockTriangles,
               const Terrain &terrain,
               CollisionSystem &collision,
               std::uint32_t worldSeed = 4710u,
               GameDifficulty difficulty = GameDifficulty::HARD);
    // Build the compact Dev camera-tuning playground centered at the origin.
    void buildCameraLab(const AABB &rockLocalBounds,
                        const std::vector<glm::vec3> &rockTriangles,
                        const Terrain &terrain,
                        CollisionSystem &collision);

    // Return the highest drivable surface (terrain + low pads/floors) at (x, z).
    float surfaceHeightAt(const glm::vec3 &position, const Terrain &terrain) const;
    bool isOnLandingPad(const glm::vec3 &position) const;
    bool isOnBoostPad(const glm::vec3 &position) const;

private:
    static std::vector<DistrictSpec> districtLayout();
    static std::vector<glm::vec2> rocketCorners();

    void addBuilding(const glm::vec3 &center, const glm::vec3 &size,
                     Material material, CollisionSystem &collision, bool solid = true);
    void addLocalBox(const DistrictTransform &tx, float lx, float y, float lz,
                     float sx, float sy, float sz, Material material,
                     CollisionSystem &collision, bool solid = true);
    float addTier(float x, float z, float baseY, float width, float height,
                  float depth, Material material, CollisionSystem &collision);
    void addCityBlock(const DistrictTransform &tx, float lx, float lz,
                      float baseW, float baseD, float baseH,
                      float roofW, float roofD, float roofH,
                      Material baseMat, Material roofMat,
                      const Terrain &terrain, CollisionSystem &collision);
    void addDistrictRoads(const DistrictSpec &spec, CollisionSystem &collision);
    void addHubRoads(CollisionSystem &collision);
    void addRocketPad(float x, float z, float yawDeg,
                      const Terrain &terrain, CollisionSystem &collision);
    void addBoostPad(float x, float z, const Terrain &terrain, CollisionSystem &collision);
    void addFactory(const DistrictTransform &tx, float localX, float localZ,
                    const AABB &rockLocalBounds,
                    const std::vector<glm::vec3> &rockTriangles,
                    const Terrain &terrain, CollisionSystem &collision);
    void addCrater(const DistrictTransform &tx, float localX, float localZ,
                   const AABB &rockLocalBounds,
                   const std::vector<glm::vec3> &rockTriangles,
                   const Terrain &terrain, CollisionSystem &collision);
    void addDistrict(const DistrictSpec &spec,
                     const AABB &rockLocalBounds,
                     const std::vector<glm::vec3> &rockTriangles,
                     const Terrain &terrain, CollisionSystem &collision,
                     std::uint32_t worldSeed = 4710u,
                     GameDifficulty difficulty = GameDifficulty::HARD);
    OrientedBox addRock(const glm::vec3 &groundOffsetPos, const glm::vec3 &size, float yaw,
                        const AABB &rockLocalBounds,
                        const std::vector<glm::vec3> &rockTriangles,
                        const Terrain &terrain, CollisionSystem &collision);
};
