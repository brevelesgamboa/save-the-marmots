#pragma once

#include <algorithm>
#include <vector>
#include <glm/glm.hpp>

// Axis-Aligned Bounding Box for collision detection
struct AABB
{
    glm::vec3 min;
    glm::vec3 max;

    AABB()
        : min(0.0f), max(0.0f)
    {
    }

    AABB(const glm::vec3 &inMin, const glm::vec3 &inMax)
        : min(inMin), max(inMax)
    {
    }

    // Check if a point (with an optional collision sphere radius) penetrates this box
    bool containsPoint(const glm::vec3 &pt, float radius = 0.0f) const
    {
        return (pt.x >= min.x - radius && pt.x <= max.x + radius) &&
               (pt.y >= min.y - radius && pt.y <= max.y + radius) &&
               (pt.z >= min.z - radius && pt.z <= max.z + radius);
    }

    // Check overlap with another AABB
    bool intersects(const AABB &other) const
    {
        return (max.x >= other.min.x && min.x <= other.max.x) &&
               (max.y >= other.min.y && min.y <= other.max.y) &&
               (max.z >= other.min.z && min.z <= other.max.z);
    }
};

class CollisionSystem
{
public:
    std::vector<AABB> staticColliders;
    glm::vec2 worldBoundsMin = glm::vec2(-198.0f, -198.0f);
    glm::vec2 worldBoundsMax = glm::vec2(198.0f, 198.0f);
    float groundLevel = 0.5f;

    void addBox(const glm::vec3 &min, const glm::vec3 &max)
    {
        staticColliders.emplace_back(min, max);
    }

    // Check if candidate point collides with world limits or static colliders
    bool isColliding(const glm::vec3 &pos, float radius = 0.6f) const
    {
        // Ground and world boundary checks
        if (pos.y < groundLevel) return true;
        if (pos.x < worldBoundsMin.x || pos.x > worldBoundsMax.x) return true;
        if (pos.z < worldBoundsMin.y || pos.z > worldBoundsMax.y) return true;

        for (const auto &box : staticColliders) {
            if (box.containsPoint(pos, radius)) {
                return true;
            }
        }
        return false;
    }

    // Attempt to move from currentPos to desiredPos with axis-sliding collision resolution
    glm::vec3 resolveMovement(const glm::vec3 &currentPos, const glm::vec3 &desiredPos, float radius = 0.6f) const
    {
        glm::vec3 resolved = currentPos;

        // Try X axis movement
        glm::vec3 stepX(desiredPos.x, resolved.y, resolved.z);
        if (!isColliding(stepX, radius)) {
            resolved.x = desiredPos.x;
        }

        // Try Y axis movement
        glm::vec3 stepY(resolved.x, desiredPos.y, resolved.z);
        if (!isColliding(stepY, radius)) {
            resolved.y = desiredPos.y;
        }

        // Try Z axis movement
        glm::vec3 stepZ(resolved.x, resolved.y, desiredPos.z);
        if (!isColliding(stepZ, radius)) {
            resolved.z = desiredPos.z;
        }

        return resolved;
    }
};
