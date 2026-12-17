#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Collision.h"

struct ChaseCameraParams
{
    float distance = 11.1f;
    float pitchDeg = 6.0f;
    float slopeFollow = 0.55f;
    float lookAheadGain = 0.22f;
    float baseFovDeg = 45.0f;
    float climbFovBoostDeg = 25.0f;
    bool autoRecenter = true;
};

struct ChaseCameraOutput
{
    glm::vec3 eye{0.0f};
    glm::vec3 target{0.0f};
    glm::mat4 view{1.0f};
    float fovDegrees = 45.0f;
};

// Controllable 3rd-person chase camera with tunable parameters and slope-adaptive FOV.
class ChaseCamera
{
public:
    static ChaseCameraParams defaultParams(bool /*veryHard*/)
    {
        ChaseCameraParams p;
        p.distance = 11.1f;
        p.pitchDeg = 6.0f;
        p.slopeFollow = 0.55f;
        p.lookAheadGain = 0.22f;
        p.baseFovDeg = 45.0f;
        p.climbFovBoostDeg = 25.0f;
        p.autoRecenter = true;
        return p;
    }

    static float defaultPitchRad(bool veryHard) { return glm::radians(defaultParams(veryHard).pitchDeg); }

    void reset(bool veryHard = false)
    {
        if (!paramsCustomized) {
            params = defaultParams(veryHard);
        }
        yawOffset = 0.0f;
        pitch = glm::radians(params.pitchDeg);
        orbitHoldTimer = 0.0f;
        smoothedSlopeBias = 0.0f;
        smoothedSlopePitch = 0.0f;
        smoothedCamOffsetY = 0.0f;
        smoothedDistScale = 1.0f;
        smoothedFovDeg = params.baseFovDeg;
        lastSlopeDeg = 0.0f;
        initialized = false;
    }

    void resetDefaults(bool veryHard)
    {
        paramsCustomized = false;
        reset(veryHard);
    }

    void setParams(const ChaseCameraParams &nextParams, bool syncPitchToDefault = false)
    {
        params = nextParams;
        paramsCustomized = true;
        if (syncPitchToDefault) {
            pitch = glm::clamp(glm::radians(params.pitchDeg), 0.10f, 0.85f);
        }
    }

    const ChaseCameraParams &getParams() const { return params; }
    bool isCustomized() const { return paramsCustomized; }

    void snapViewOnly()
    {
        initialized = false;
    }

    void addMouseOrbit(float deltaYawRad, float deltaPitchRad)
    {
        yawOffset = glm::clamp(yawOffset + deltaYawRad, -1.92f, 1.92f);
        pitch = glm::clamp(pitch + deltaPitchRad, 0.10f, 0.85f);
        orbitHoldTimer = 2.0f;
    }

    void addKeyOrbit(float yawInput, float pitchInput, float deltaTime)
    {
        if (yawInput == 0.0f && pitchInput == 0.0f) return;
        yawOffset = glm::clamp(yawOffset + yawInput * 1.65f * deltaTime, -1.92f, 1.92f);
        pitch = glm::clamp(pitch + pitchInput * 0.95f * deltaTime, 0.10f, 0.85f);
        orbitHoldTimer = 2.0f;
    }

    ChaseCameraOutput update(float deltaTime,
                             const glm::vec3 &carPos,
                             float carYaw,
                             float carForwardSpeed,
                             bool /*veryHard*/,
                             const std::function<float(float, float)> &terrainHeight,
                             const std::vector<AABB> &solidBoxes)
    {
        float dt = glm::clamp(deltaTime, 0.0001f, 0.1f);

        if (orbitHoldTimer > 0.0f) {
            orbitHoldTimer = std::max(0.0f, orbitHoldTimer - dt);
        } else if (params.autoRecenter && std::abs(carForwardSpeed) > 6.0f && std::abs(yawOffset) > 0.001f) {
            yawOffset *= std::exp(-2.0f * dt);
            if (std::abs(yawOffset) < 0.002f) yawOffset = 0.0f;
        }

        glm::vec3 carForward(-std::sin(carYaw), 0.0f, -std::cos(carYaw));
        float viewYaw = carYaw + yawOffset;
        glm::vec3 viewForward(-std::sin(viewYaw), 0.0f, -std::cos(viewYaw));

        // Pivot on the car when orbited, keeping modest forward gaze when facing ahead.
        float aheadFactor = std::max(0.0f, std::cos(yawOffset));
        glm::vec2 targetXZ(carPos.x + carForward.x * (2.2f * aheadFactor),
                           carPos.z + carForward.z * (2.2f * aheadFactor));

        float carGround = terrainHeight ? terrainHeight(carPos.x, carPos.z) : carPos.y;
        float aheadGround = terrainHeight
            ? terrainHeight(carPos.x + carForward.x * 10.0f, carPos.z + carForward.z * 10.0f)
            : carGround;
        float behindGround = terrainHeight
            ? terrainHeight(carPos.x - viewForward.x * 9.0f, carPos.z - viewForward.z * 9.0f)
            : carGround;

        // Compare terrain ahead and behind the car so steep climbs stay readable:
        // aheadAngle lifts the target toward hilltops and widens FOV, while rearAngle lowers the arm
        // when climbing (and raises it above crater rims behind the car when descending).
        float aheadAngle = std::atan2(aheadGround - carGround, 10.0f);
        float rearAngle = std::atan2(carGround - behindGround, 9.0f);
        lastSlopeDeg = glm::degrees(aheadAngle);

        float desiredSlopeBias = glm::clamp(aheadGround - carGround, -2.5f, 6.5f) *
                                 params.lookAheadGain * aheadFactor;
        float desiredSlopePitch = glm::clamp(rearAngle * params.slopeFollow, -0.45f, 0.65f);
        float climbFactor = std::max(glm::clamp(aheadAngle / 0.52f, 0.0f, 1.0f),
                                     glm::clamp(rearAngle / 0.55f, 0.0f, 1.0f) * 0.65f);
        float desiredFovDeg = params.baseFovDeg + params.climbFovBoostDeg * climbFactor * aheadFactor;

        // Smooth height relative to carPos.y (not absolute world Y) so steep climbs or drops
        // don't make the car drift toward the top or bottom edge of the screen.
        if (!initialized) {
            smoothedSlopeBias = desiredSlopeBias;
            smoothedSlopePitch = desiredSlopePitch;
            smoothedFovDeg = desiredFovDeg;
        } else {
            float slopeAlpha = 1.0f - std::exp(-7.0f * dt);
            smoothedSlopeBias += (desiredSlopeBias - smoothedSlopeBias) * slopeAlpha;
            smoothedSlopePitch += (desiredSlopePitch - smoothedSlopePitch) * slopeAlpha;
            smoothedFovDeg += (desiredFovDeg - smoothedFovDeg) * (1.0f - std::exp(-5.0f * dt));
        }

        float armPitch = glm::clamp(pitch - smoothedSlopePitch, -0.28f, 0.90f);
        float baseDist = params.distance;
        float horizDist = baseDist * std::cos(armPitch);
        float vertOffset = baseDist * std::sin(armPitch);

        glm::vec2 fullCamXZ = targetXZ - glm::vec2(viewForward.x, viewForward.z) * horizDist;

        // Pull camera closer if orbiting behind a skyscraper or solid rocket structure.
        float distScale = 1.0f;
        float targetY = carPos.y + 1.65f + smoothedSlopeBias;
        glm::vec3 probeOrigin(carPos.x, carPos.y + 1.85f, carPos.z);
        glm::vec3 fullCam(fullCamXZ.x, targetY + vertOffset, fullCamXZ.y);
        for (const AABB &box : solidBoxes) {
            if (box.max.y - box.min.y < 1.2f) continue;
            for (int step = 2; step <= 8; ++step) {
                float frac = static_cast<float>(step) / 8.0f;
                if (frac >= distScale) break;
                glm::vec3 sample = glm::mix(probeOrigin, fullCam, frac);
                if (box.containsPoint(sample, 0.7f)) {
                    distScale = std::max(0.35f, frac - 0.1f);
                    break;
                }
            }
        }

        // Smooth height relative to carPos.y (not absolute world Y) so steep climbs or drops
        // don't make the car drift toward the top or bottom edge of the screen.
        if (!initialized) {
            smoothedDistScale = distScale;
        } else {
            smoothedDistScale += (distScale - smoothedDistScale) * (1.0f - std::exp(-12.0f * dt));
        }

        glm::vec2 outXZ = targetXZ - glm::vec2(viewForward.x, viewForward.z) * (horizDist * smoothedDistScale);
        float desiredCamOffsetY = 1.65f + smoothedSlopeBias + vertOffset * smoothedDistScale;

        if (terrainHeight) {
            float endMinY = terrainHeight(outXZ.x, outXZ.y) + 2.2f;
            desiredCamOffsetY = std::max(desiredCamOffsetY, endMinY - carPos.y);

            glm::vec2 midXZ = glm::mix(targetXZ, outXZ, 0.6f);
            float midSafeY = terrainHeight(midXZ.x, midXZ.y) + 1.3f;
            float midRayY = targetY + ((carPos.y + desiredCamOffsetY) - targetY) * 0.6f;
            if (midSafeY > midRayY) {
                desiredCamOffsetY += std::min((midSafeY - midRayY) * 1.15f, 4.5f);
            }
        }

        // Smooth height relative to carPos.y (not absolute world Y) so steep climbs or drops
        // don't make the car drift toward the top or bottom edge of the screen.
        if (!initialized) {
            smoothedCamOffsetY = desiredCamOffsetY;
            initialized = true;
        } else {
            smoothedCamOffsetY += (desiredCamOffsetY - smoothedCamOffsetY) * (1.0f - std::exp(-10.0f * dt));
        }

        float finalY = carPos.y + smoothedCamOffsetY;
        if (terrainHeight) {
            finalY = std::max(finalY, terrainHeight(outXZ.x, outXZ.y) + 2.2f);
        }

        ChaseCameraOutput out;
        out.target = glm::vec3(targetXZ.x, targetY, targetXZ.y);
        out.eye = glm::vec3(outXZ.x, finalY, outXZ.y);
        out.view = glm::lookAt(out.eye, out.target, glm::vec3(0.0f, 1.0f, 0.0f));
        out.fovDegrees = smoothedFovDeg;
        return out;
    }

    float getYawOffset() const { return yawOffset; }
    float getPitch() const { return pitch; }
    float getFovDegrees() const { return smoothedFovDeg; }
    float getLastSlopeDeg() const { return lastSlopeDeg; }

private:
    ChaseCameraParams params{};
    bool paramsCustomized = false;
    float yawOffset = 0.0f;
    float pitch = 0.10471976f; // 6.0 deg
    float orbitHoldTimer = 0.0f;
    float smoothedSlopeBias = 0.0f;
    float smoothedSlopePitch = 0.0f;
    float smoothedCamOffsetY = 0.0f;
    float smoothedDistScale = 1.0f;
    float smoothedFovDeg = 45.0f;
    float lastSlopeDeg = 0.0f;
    bool initialized = false;
};
