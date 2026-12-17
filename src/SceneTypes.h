#pragma once

#include <memory>
#include <vector>
#include <glm/glm.hpp>

class Shape;

enum class GameDifficulty
{
    NORMAL,
    HARD,
    VERY_HARD
};

enum Material
{
    PAINT,
    ROCK,
    PAD,
    GROUND,
    RUBBER,
    METAL,
    SUIT,
    MARMOT,
    BUILDING_DARK,
    BUILDING_BLUE,
    BUILDING_WHITE,
    TRACK,
    ROAD,
    ROBOT,
    LEADER,
    LASER,
    LASER_WARN,
    BOOST_PAD,
    FACTORY_WALL,
    FACTORY_ROOF,
    FACTORY_DOOR,
    FACTORY_CHIMNEY
};

struct CarPart
{
    std::shared_ptr<Shape> mesh;
    Material material;
};

struct BuildingInstance
{
    glm::vec3 position;
    glm::vec3 scale;
    Material material;
    bool solid = true;
};

struct PropInstance
{
    glm::vec3 position;
    glm::vec3 scale;
    float yaw;
};

struct FlatZone
{
    glm::vec2 minXZ;
    glm::vec2 maxXZ;
    float targetHeight = 0.0f;
    float blendMargin = 16.0f;
};

struct MarmotPath
{
    std::vector<glm::vec2> waypointsXZ;
    float speed = 15.0f;
    float scale = 1.2f;
    float hoverHeight = 1.6f;
    float phase = 0.0f;
    float pickupRadius = 3.2f;
    float pickupHeightAbove = 2.8f;
};
