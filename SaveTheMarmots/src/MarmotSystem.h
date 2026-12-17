#pragma once

#include <cstddef>
#include <functional>
#include <vector>
#include <glm/glm.hpp>

#include "Collision.h"
#include "SceneTypes.h"

struct MarmotAgent
{
    std::vector<glm::vec2> waypoints;
    std::size_t nextWaypoint = 1;

    glm::vec3 position{0.0f};
    glm::vec3 facing{0.0f, 0.0f, 1.0f}; // marmot model faces +Z
    float yaw = 0.0f;
    float scale = 1.8f;
    float hoverHeight = 1.6f;
    float phase = 0.0f;
    float speed = 8.0f;
    float pickupRadius = 3.2f;
    float pickupHeightAbove = 2.8f;

    bool active = true;
};

class MarmotSystem
{
public:
    using SurfaceHeight = std::function<float(float, float)>;

    void reset(const std::vector<MarmotPath> &paths, const SurfaceHeight &surfaceHeight);
    void update(float deltaTime, const SurfaceHeight &surfaceHeight);
    bool tagOne(const OrientedBox &carBounds, glm::vec3 &hitPos, std::size_t *outIndex = nullptr);
    void restore(std::size_t index);
    std::size_t deactivateExcess(std::size_t keepActiveCount);
    std::vector<glm::vec3> findContacts(const OrientedBox &carBounds) const;
    bool findNearestActive(const glm::vec3 &fromPos, glm::vec3 &outPos, float &outDistXZ) const;

    std::size_t activeCount() const;
    std::size_t totalCount() const { return marmots.size(); }
    float getAnimTime() const { return animTime; }
    const std::vector<MarmotAgent> &getMarmots() const { return marmots; }
    glm::vec3 jetpackNozzlePosition(const MarmotAgent &marmot) const;

private:
    std::vector<MarmotAgent> marmots;
    float animTime = 0.0f;
};
