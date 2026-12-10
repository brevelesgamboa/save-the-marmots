#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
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

    // Expand the box by the camera radius before checking its position.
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

// A box rotated around the world's Y axis. Scene props and the car stay upright.
struct OrientedBox
{
    glm::vec3 center;
    glm::vec3 halfExtents;
    float yaw;

    OrientedBox(const glm::vec3 &center, const glm::vec3 &halfExtents, float yaw = 0.0f)
        : center(center), halfExtents(glm::abs(halfExtents)), yaw(yaw)
    {
    }

    static OrientedBox fromLocalBounds(const AABB &local, const glm::vec3 &position,
                                       float yaw, const glm::vec3 &scale = glm::vec3(1.0f))
    {
        glm::vec3 offset = 0.5f * (local.min + local.max) * scale;
        float c = std::cos(yaw), s = std::sin(yaw);
        return OrientedBox(position + glm::vec3(c * offset.x + s * offset.z, offset.y,
                                                -s * offset.x + c * offset.z),
                           0.5f * (local.max - local.min) * scale, yaw);
    }

    AABB worldBounds() const
    {
        float c = std::abs(std::cos(yaw)), s = std::abs(std::sin(yaw));
        glm::vec3 extent(c * halfExtents.x + s * halfExtents.z, halfExtents.y,
                         s * halfExtents.x + c * halfExtents.z);
        return AABB(center - extent, center + extent);
    }

    bool intersects(const OrientedBox &other) const
    {
        glm::vec3 delta = other.center - center;
        if (std::abs(delta.y) > halfExtents.y + other.halfExtents.y) return false;

        // Separating axis theorem: test both boxes' side/forward axes in X/Z.
        // The shared vertical axis was tested above, so these four are sufficient.
        glm::vec3 axes[] = {{std::cos(yaw), 0.0f, -std::sin(yaw)},
                            {std::sin(yaw), 0.0f, std::cos(yaw)}};
        glm::vec3 otherAxes[] = {{std::cos(other.yaw), 0.0f, -std::sin(other.yaw)},
                                 {std::sin(other.yaw), 0.0f, std::cos(other.yaw)}};
        auto separated = [&](const glm::vec3 &axis) {
            float radius = halfExtents.x * std::abs(glm::dot(axis, axes[0])) +
                           halfExtents.z * std::abs(glm::dot(axis, axes[1]));
            float otherRadius = other.halfExtents.x * std::abs(glm::dot(axis, otherAxes[0])) +
                                other.halfExtents.z * std::abs(glm::dot(axis, otherAxes[1]));
            return std::abs(glm::dot(delta, axis)) > radius + otherRadius;
        };
        for (const auto &axis : axes) if (separated(axis)) return false;
        for (const auto &axis : otherAxes) if (separated(axis)) return false;
        return true;
    }

    bool containsPoint(const glm::vec3 &point, float radius = 0.0f) const
    {
        // Rotate into box space, then measure distance to the closest point.
        glm::vec3 delta = point - center;
        float c = std::cos(yaw), s = std::sin(yaw);
        glm::vec3 local(c * delta.x - s * delta.z, delta.y,
                        s * delta.x + c * delta.z);
        glm::vec3 closest = glm::clamp(local, -halfExtents, halfExtents);
        glm::vec3 gap = local - closest;
        return glm::dot(gap, gap) <= radius * radius;
    }

    // Upright robot body against the car footprint.
    bool intersectsCircle(const glm::vec3 &point, float radius) const
    {
        if (std::abs(point.y - center.y) > halfExtents.y + radius) return false;
        glm::vec3 delta = point - center;
        float c = std::cos(yaw), s = std::sin(yaw);
        glm::vec2 local(c * delta.x - s * delta.z, s * delta.x + c * delta.z);
        glm::vec2 half(halfExtents.x, halfExtents.z);
        glm::vec2 gap = local - glm::clamp(local, -half, half);
        return glm::dot(gap, gap) < radius * radius;
    }
};

// Static rock triangles in world coordinates, with a cheap outer-box rejection.
class MeshCollider
{
public:
    MeshCollider(const std::vector<glm::vec3> &localTriangles, const glm::mat4 &model);
    bool intersects(const OrientedBox &box) const;
    bool intersectsSphere(const glm::vec3 &center, float radius) const;

private:
    AABB bounds;
    std::vector<glm::vec3> triangles;
    bool containsPoint(const glm::vec3 &point) const;
};

class CollisionSystem
{
public:
    using GroundHeight = std::function<float(float, float)>;

    std::vector<AABB> staticColliders;
    std::vector<OrientedBox> orientedColliders;
    std::vector<MeshCollider> meshColliders;
    glm::vec2 worldBoundsMin = glm::vec2(-470.0f, -470.0f);
    glm::vec2 worldBoundsMax = glm::vec2(470.0f, 470.0f);
    float groundLevel = 0.5f;
    GroundHeight groundHeight;

    void addBox(const glm::vec3 &min, const glm::vec3 &max)
    {
        staticColliders.emplace_back(min, max);
    }

    void addOrientedBox(const OrientedBox &box)
    {
        orientedColliders.push_back(box);
    }

    // Low floors/pads are sampled as driving surfaces, rather than solid walls.
    bool blocksVehicle(const OrientedBox &bounds, float drivableHeight = 0.5f) const
    {
        AABB outer = bounds.worldBounds();
        if (outer.min.x < worldBoundsMin.x || outer.max.x > worldBoundsMax.x ||
            outer.min.z < worldBoundsMin.y || outer.max.z > worldBoundsMax.y) return true;
        for (const auto &box : staticColliders) {
            if (box.max.y <= drivableHeight || !outer.intersects(box)) continue;
            if (bounds.intersects(OrientedBox(0.5f * (box.min + box.max),
                                             0.5f * (box.max - box.min)))) return true;
        }
        for (const auto &box : orientedColliders) {
            AABB boxOuter = box.worldBounds();
            if (boxOuter.max.y <= drivableHeight || !outer.intersects(boxOuter)) continue;
            if (bounds.intersects(box)) return true;
        }
        for (const auto &mesh : meshColliders) {
            if (mesh.intersects(bounds)) return true;
        }
        return false;
    }

    float terrainHeightAt(float x, float z) const
    {
        return groundHeight ? groundHeight(x, z) : 0.0f;
    }

    bool isBlockedByObjects(const glm::vec3 &pos, float radius = 0.6f) const
    {
        if (pos.x < worldBoundsMin.x || pos.x > worldBoundsMax.x) return true;
        if (pos.z < worldBoundsMin.y || pos.z > worldBoundsMax.y) return true;

        for (const auto &box : staticColliders) {
            if (box.containsPoint(pos, radius)) {
                return true;
            }
        }
        for (const auto &box : orientedColliders) {
            if (box.containsPoint(pos, radius)) return true;
        }
        for (const auto &mesh : meshColliders) {
            if (mesh.intersectsSphere(pos, radius)) return true;
        }
        return false;
    }

    // Camera checks against the terrain ground, world edges, and static geometry.
    bool isColliding(const glm::vec3 &pos, float radius = 0.6f) const
    {
        if (pos.y < terrainHeightAt(pos.x, pos.z) + groundLevel) return true;
        return isBlockedByObjects(pos, radius);
    }

    // Move one axis at a time so the camera slides along walls and over hills.
    glm::vec3 resolveMovement(const glm::vec3 &currentPos, const glm::vec3 &desiredPos, float radius = 0.6f) const
    {
        glm::vec3 resolved = currentPos;

        auto tryHorizontalStep = [&](int axis) {
            glm::vec3 step = resolved;
            step[axis] = desiredPos[axis];
            float minGround = terrainHeightAt(step.x, step.z) + groundLevel;
            if (step.y < minGround) step.y = minGround;
            if (!isBlockedByObjects(step, radius)) {
                resolved = step;
            }
        };

        tryHorizontalStep(0);
        tryHorizontalStep(2);

        glm::vec3 stepY(resolved.x, desiredPos.y, resolved.z);
        if (!isColliding(stepY, radius)) {
            resolved.y = desiredPos.y;
        }

        return resolved;
    }
};
