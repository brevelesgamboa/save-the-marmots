#include "MarmotSystem.h"

#include <algorithm>
#include <cmath>
#include <limits>

void MarmotSystem::reset(const std::vector<MarmotPath> &paths, const SurfaceHeight &surfaceHeight)
{
    marmots.clear();
    animTime = 0.0f;

    for (const auto &cfg : paths) {
        if (cfg.waypointsXZ.empty()) continue;

        MarmotAgent m;
        m.waypoints = cfg.waypointsXZ;
        m.nextWaypoint = cfg.waypointsXZ.size() > 1 ? 1 : 0;
        m.scale = cfg.scale;
        m.hoverHeight = cfg.hoverHeight;
        m.phase = cfg.phase;
        m.speed = cfg.speed;
        m.pickupRadius = cfg.pickupRadius;
        m.pickupHeightAbove = cfg.pickupHeightAbove;

        glm::vec2 start = m.waypoints[0];
        float groundY = surfaceHeight ? surfaceHeight(start.x, start.y) : 0.0f;
        m.position = glm::vec3(start.x, groundY + m.hoverHeight, start.y);

        if (m.waypoints.size() > 1) {
            glm::vec2 delta = m.waypoints[1] - start;
            if (glm::dot(delta, delta) > 1e-6f) {
                glm::vec2 dir = glm::normalize(delta);
                m.facing = glm::vec3(dir.x, 0.0f, dir.y);
                // Model faces +Z at zero yaw, so rotate +Z toward facing.
                m.yaw = std::atan2(m.facing.x, m.facing.z);
            }
        }
        marmots.push_back(std::move(m));
    }
}

void MarmotSystem::update(float deltaTime, const SurfaceHeight &surfaceHeight)
{
    if (!std::isfinite(deltaTime) || deltaTime <= 0.0f) return;
    float dt = std::min(deltaTime, 0.1f);
    animTime += dt;

    for (auto &m : marmots) {
        if (!m.active || m.waypoints.empty()) continue;
        if (m.waypoints.size() < 2 || m.speed <= 0.0f) {
            // Keep rock-top marmots hovering still in place without bob or patrol animation.
            float groundY = surfaceHeight ? surfaceHeight(m.position.x, m.position.z) : 0.0f;
            m.position.y = groundY + m.hoverHeight;
            continue;
        }

        // Move toward the next waypoint on X/Z, then switch when close.
        glm::vec2 posXZ(m.position.x, m.position.z);
        glm::vec2 target = m.waypoints[m.nextWaypoint];
        glm::vec2 toTarget = target - posXZ;
        float dist = glm::length(toTarget);

        if (dist < 1.0f) {
            m.nextWaypoint = (m.nextWaypoint + 1) % m.waypoints.size();
            target = m.waypoints[m.nextWaypoint];
            toTarget = target - posXZ;
            dist = glm::length(toTarget);
        }

        if (dist > 0.0001f) {
            glm::vec2 dir = toTarget / dist;
            float step = std::min(m.speed * dt, dist);
            posXZ += dir * step;

            glm::vec3 targetFacing(dir.x, 0.0f, dir.y);
            m.facing = glm::normalize(glm::mix(m.facing, targetFacing, 1.0f - std::exp(-8.0f * dt)));
            m.yaw = std::atan2(m.facing.x, m.facing.z);
        }

        float groundY = surfaceHeight ? surfaceHeight(posXZ.x, posXZ.y) : 0.0f;
        float bob = 0.25f * std::sin(animTime * 4.0f + m.phase);
        m.position = glm::vec3(posXZ.x, groundY + m.hoverHeight + bob, posXZ.y);
    }
}

namespace
{
bool contactsCar(const OrientedBox &carBounds, const MarmotAgent &m)
{
    if (!m.active) return false;
    float carBottom = carBounds.center.y - carBounds.halfExtents.y;
    float carTop = carBounds.center.y + carBounds.halfExtents.y;
    if (carTop < m.position.y - 1.4f || carBottom > m.position.y + m.pickupHeightAbove) return false;
    glm::vec3 checkPt(m.position.x, carBounds.center.y, m.position.z);
    return carBounds.intersectsCircle(checkPt, m.pickupRadius);
}
}

bool MarmotSystem::tagOne(const OrientedBox &carBounds, glm::vec3 &hitPos, std::size_t *outIndex)
{
    for (std::size_t i = 0; i < marmots.size(); ++i) {
        auto &m = marmots[i];
        if (contactsCar(carBounds, m)) {
            m.active = false;
            hitPos = m.position;
            if (outIndex) *outIndex = i;
            return true;
        }
    }
    return false;
}

void MarmotSystem::restore(std::size_t index)
{
    if (index < marmots.size()) {
        marmots[index].active = true;
    }
}

std::size_t MarmotSystem::deactivateExcess(std::size_t keepActiveCount)
{
    std::size_t currentActive = activeCount();
    if (currentActive <= keepActiveCount) return 0;

    std::size_t toDisable = currentActive - keepActiveCount;
    std::size_t disabled = 0;
    for (auto &m : marmots) {
        if (!m.active) continue;
        m.active = false;
        ++disabled;
        if (disabled >= toDisable) break;
    }
    return disabled;
}

std::vector<glm::vec3> MarmotSystem::findContacts(const OrientedBox &carBounds) const
{
    std::vector<glm::vec3> hits;
    for (const auto &m : marmots) {
        if (contactsCar(carBounds, m)) {
            hits.push_back(m.position);
        }
    }
    return hits;
}

bool MarmotSystem::findNearestActive(const glm::vec3 &fromPos, glm::vec3 &outPos, float &outDistXZ) const
{
    bool found = false;
    float bestDistSq = std::numeric_limits<float>::max();
    for (const auto &m : marmots) {
        if (!m.active) continue;
        float dx = m.position.x - fromPos.x;
        float dz = m.position.z - fromPos.z;
        float distSq = dx * dx + dz * dz;
        if (distSq < bestDistSq) {
            bestDistSq = distSq;
            outPos = m.position;
            found = true;
        }
    }
    if (found) outDistXZ = std::sqrt(bestDistSq);
    return found;
}

std::size_t MarmotSystem::activeCount() const
{
    std::size_t count = 0;
    for (const auto &m : marmots) {
        if (m.active) ++count;
    }
    return count;
}

glm::vec3 MarmotSystem::jetpackNozzlePosition(const MarmotAgent &marmot) const
{
    return marmot.position - marmot.facing * (0.34f * marmot.scale) +
           glm::vec3(0.0f, 0.56f * marmot.scale, 0.0f);
}
