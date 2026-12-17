/*
 * Based on the course starter by Z. Wood, S. Sueda, and I. Dunn.
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>
#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <tiny_obj_loader/tiny_obj_loader.h>

#include "Bezier.h"
#include "BoidSystem.h"
#include "CarController.h"
#include "ChaseCamera.h"
#include "Collision.h"
#include "GLSL.h"
#include "HudText.h"
#include "LaserSystem.h"
#include "Level.h"
#include "MarmotSystem.h"
#include "MeteorSystem.h"
#include "MusicSystem.h"
#include "particleSys.h"
#include "Program.h"
#include "SceneTypes.h"
#include "Shape.h"
#include "Spline.h"
#include "Terrain.h"
#include "Texture.h"
#include "WindowManager.h"

using namespace std;
using namespace glm;

class Application : public EventCallbacks
{
public:
    WindowManager *windowManager = nullptr;
    shared_ptr<Program> prog, texProg;
    shared_ptr<Program> skyProg;
    shared_ptr<Shape> moonRock, cube;
    vector<vec3> rockCollisionTriangles;
    vector<shared_ptr<Shape>> marmot;
    vector<shared_ptr<Shape>> jetpack;
    vector<shared_ptr<Shape>> rocket;
    mat4 marmotTransform;
    struct BuildingStyle
    {
        shared_ptr<Texture> texture;
        float tileSize = 0.0f;
    };
    shared_ptr<Texture> groundTexture;
    shared_ptr<Texture> carTexture;
    shared_ptr<Texture> marmotTexture;
    shared_ptr<Texture> jetpackTexture;
    shared_ptr<Texture> rocketTexture;
    shared_ptr<Texture> skyTexture;
    std::map<Material, BuildingStyle> surfaceStyles;
    shared_ptr<Program> partProg;
    shared_ptr<Texture> sparkTexture;
    GLuint skyVAO;

    vector<CarPart> car;
    CarController vehicle;
    bool drivingMode = true;
    AABB carLocalBounds; // Measured from all parts of the car model.
    vec3 carVisualUp{0.0f, 1.0f, 0.0f};
    static constexpr int maxRoofMarmots = 3;
    vector<size_t> roofMarmotIndices;
    int rescuedMarmots = 0;
    int health = 100;
    float crashCooldown = 0.0f;
    float outOfBoundsCooldown = 0.0f;
    float boostPadCooldown = 0.0f;
    bool wasBoosting = false;
    static constexpr float damageFlashDuration = 0.25f;
    float damageFlashTimer = 0.0f;
    GameDifficulty difficulty = GameDifficulty::NORMAL;
    bool showStartOverlay = true;
    bool devMode = false;
    bool cameraLabMode = false;
    int selectedCamParam = 0;
    static constexpr int numCamParams = 7;
    std::uint32_t worldSeed = 4710u;
    float runTimer = 0.0f;
    bool runStarted = false;
    float bestTimeNormal = 0.0f;
    bool hasBestNormal = false;
    float bestTimeHard = 0.0f;
    bool hasBestHard = false;
    float bestTimeVeryHard = 0.0f;
    bool hasBestVeryHard = false;
    bool newRecord = false;
    bool runCompleted = false;
    int robotsSmashed = 0;
    int hitsTaken = 0;
    int fullDeliveries = 0;

    Level level;
    Terrain terrain;
    MarmotSystem marmotSystem;
    LaserSystem laserSystem;
    MeteorSystem meteorSystem;
    MusicSystem musicSystem;
    HudText hud;
    string hudBanner;
    float hudBannerTimer = 0.0f;

    vector<BoidSystem> flocks;
    bool boidsPaused = false;
    bool boidOverview = false;
    float robotAnimationTime = 0.0f;
    particleSys sparks{vec3(0.0f)};
    // Pre-allocated pools keep explosions, jetpacks, and meteor trails off per-frame GL allocs.
    particleSys boostSparks{vec3(0.0f)};
    particleSys marmotJetPool{vec3(0.0f), 760, ParticleStyle::JETPACK};
    particleSys meteorTrailPool{vec3(0.0f), 960, ParticleStyle::METEOR_TRAIL};
    particleSys burstPool{vec3(0.0f), 960, ParticleStyle::BURST};
    particleSys jumpSparks{vec3(0.0f), 256, ParticleStyle::ROCKET_JUMP};
    float jetSpawnCarry = 0.0f;
    float meteorTrailCarry = 0.0f;
    float jumpJetTimer = 0.0f;
    float jumpJetCarry = 0.0f;
    float driftSparkCarry = 0.0f;

    // Free-camera and controllable driving chase camera state.
    ChaseCamera chaseCamera;
    vec3 cameraPosition = vec3(-74.0f, 6.0f, 70.0f);
    const vec3 worldUp = vec3(0.0f, 1.0f, 0.0f);
    float phi = radians(-8.0f);    // Pitch: look up/down
    float theta = radians(-90.0f); // Yaw: look North along -Z
    const float mouseSensitivity = radians(0.1f); // Turn 0.1 degree per mouse pixel.
    double lastMouseX = 0.0, lastMouseY = 0.0;
    bool firstMouse = true;
    bool darkPaint = false;
    vec3 lightPosition = vec3(-20.0f, 110.0f, 25.0f);

    // Held keys control movement; single presses toggle settings.
    bool keys[1024] = {false};
    float lastFrameTime = 0.0f;

    // camera tour (G key)
    bool inTour = false;
    vector<Spline> tourSplines;
    size_t currentTourSegment = 0;
    const vec3 tourLookAt = vec3(-5.0f, 18.0f, 5.0f);

    void initTour()
    {
        tourSplines.clear();
        currentTourSegment = 0;
        // Sweep across North District's factory, crater, and city skyline.
        tourSplines.emplace_back(
            vec3(-90.0f, 28.0f, 120.0f),
            vec3(-215.0f, 65.0f, -20.0f),
            vec3(-210.0f, 105.0f, -220.0f),
            vec3(-40.0f, 110.0f, -230.0f),
            10.0f
        );
        // Cross from North District to the 90-degree rotated East District.
        tourSplines.emplace_back(
            vec3(-40.0f, 110.0f, -230.0f),
            vec3(130.0f, 115.0f, -240.0f),
            vec3(260.0f, 105.0f, 10.0f),
            vec3(210.0f, 85.0f, 210.0f),
            11.0f
        );
        // Loop past the East crater and highway back to the central pad.
        tourSplines.emplace_back(
            vec3(210.0f, 85.0f, 210.0f),
            vec3(160.0f, 60.0f, 270.0f),
            vec3(25.0f, 45.0f, 230.0f),
            vec3(-90.0f, 28.0f, 120.0f),
            10.0f
        );
    }

    CollisionSystem collision;
    bool collisionEnabled = true;

    void keyCallback(GLFWwindow *window, int key, int, int action, int) override
    {
        // GLFW_REPEAT should not toggle settings again while a key is held.
        if (key >= 0 && key < 1024) {
            if (action == GLFW_PRESS) keys[key] = true;
            else if (action == GLFW_RELEASE) keys[key] = false;
        }
        if (action == GLFW_PRESS) {
            if (key == GLFW_KEY_F1) {
                setDevMode(!devMode);
                return;
            }
            if (key == GLFW_KEY_H) {
                showStartOverlay = !showStartOverlay;
                firstMouse = true;
                return;
            }
            if (showStartOverlay) {
                if (key == GLFW_KEY_1) {
                    selectDifficulty(GameDifficulty::NORMAL);
                } else if (key == GLFW_KEY_2) {
                    selectDifficulty(GameDifficulty::HARD);
                } else if (key == GLFW_KEY_3) {
                    selectDifficulty(GameDifficulty::VERY_HARD);
                } else if (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER ||
                           key == GLFW_KEY_SPACE) {
                    showStartOverlay = false;
                    firstMouse = true;
                } else if (key == GLFW_KEY_U) {
                    musicSystem.toggleMute();
                    cout << "Music: " << (musicSystem.isMuted() ? "muted" : "unmuted") << endl;
                } else if (key == GLFW_KEY_ESCAPE) {
                    glfwSetWindowShouldClose(window, GL_TRUE);
                }
                return;
            }
            if (key == GLFW_KEY_W || key == GLFW_KEY_A || key == GLFW_KEY_S ||
                key == GLFW_KEY_D || key == GLFW_KEY_SPACE || key == GLFW_KEY_LEFT_CONTROL) {
                boidOverview = false;
                inTour = false;
            }
            switch (key) {
                case GLFW_KEY_ESCAPE:
                    glfwSetWindowShouldClose(window, GL_TRUE);
                    break;
                case GLFW_KEY_T:
                    vehicle.reset(level.carSpawnPosition, level.carSpawnYaw);
                    carVisualUp = worldUp;
                    chaseCamera.snapViewOnly();
                    boostPadCooldown = 0.0f;
                    jumpJetTimer = 0.0f;
                    jumpJetCarry = 0.0f;
                    cout << "Car reset." << endl;
                    break;
                case GLFW_KEY_R:
                    startFreshRun(false, worldSeed);
                    cout << "Retried round on seed " << worldSeed << "." << endl;
                    break;
                case GLFW_KEY_N:
                {
                    cameraLabMode = false;
                    std::uint32_t nextSeed = (worldSeed * 1664525u + 1013904223u) % 90000u + 10000u;
                    startFreshRun(true, nextSeed);
                    cout << "Generated new terrain seed " << worldSeed << "." << endl;
                    break;
                }
                case GLFW_KEY_U:
                    musicSystem.toggleMute();
                    cout << "Music: " << (musicSystem.isMuted() ? "muted" : "unmuted") << endl;
                    break;
                case GLFW_KEY_G:
                    if (!devMode) break;
                    boidOverview = false;
                    inTour = !inTour;
                    if (inTour) initTour();
                    break;
                case GLFW_KEY_C:
                    if (!devMode) break;
                    collisionEnabled = !collisionEnabled;
                    cout << "Collision detection: " << (collisionEnabled ? "ON" : "OFF") << endl;
                    break;
                case GLFW_KEY_M:
                    if (!devMode) break;
                    darkPaint = !darkPaint;
                    break;
                case GLFW_KEY_F:
                    if (!devMode) break;
                    drivingMode = !drivingMode;
                    boidOverview = false;
                    inTour = false;
                    firstMouse = true;
                    if (!drivingMode) {
                        theta = radians(-90.0f) - vehicle.getYaw();
                        phi = radians(-18.0f);
                    } else {
                        chaseCamera.snapViewOnly();
                    }
                    cout << "Camera: " << (drivingMode ? "driving" : "free camera") << endl;
                    break;
                case GLFW_KEY_B:
                    if (!devMode) break;
                    boidOverview = !boidOverview;
                    inTour = false;
                    cout << "Camera: " << (boidOverview ? "overview" : "previous view") << endl;
                    break;
                case GLFW_KEY_K:
                    if (!devMode || !hasAnyRobots()) break;
                    // K is the manual robot-spark demo.
                    sparks.setSource(sparkSource());
                    sparks.reSet();
                    cout << "Spark burst (hold K for continuous emission)." << endl;
                    break;
                case GLFW_KEY_P:
                    if (!devMode) break;
                    boidsPaused = !boidsPaused;
                    cout << "Robots: " << (boidsPaused ? "paused" : "running") << endl;
                    break;
                case GLFW_KEY_9:
                    if (!devMode) break;
                    cameraLabMode = !cameraLabMode;
                    startFreshRun(true, worldSeed);
                    if (cameraLabMode) {
                        hudBanner = "DEV CAMERA LAB! DRIVE N/W/E/S TO TEST HILLS, CRATER, MOGULS";
                        hudBannerTimer = 4.0f;
                    }
                    cout << "Camera lab: " << (cameraLabMode ? "ON" : "OFF") << endl;
                    break;
                case GLFW_KEY_LEFT_BRACKET:
                    if (!devMode) break;
                    selectedCamParam = (selectedCamParam + numCamParams - 1) % numCamParams;
                    break;
                case GLFW_KEY_RIGHT_BRACKET:
                case GLFW_KEY_TAB:
                    if (!devMode) break;
                    selectedCamParam = (selectedCamParam + 1) % numCamParams;
                    break;
                case GLFW_KEY_MINUS:
                    if (!devMode) break;
                    adjustCameraParam(-1);
                    break;
                case GLFW_KEY_EQUAL:
                    if (!devMode) break;
                    adjustCameraParam(1);
                    break;
                case GLFW_KEY_BACKSPACE:
                    if (!devMode) break;
                    chaseCamera.resetDefaults(difficulty == GameDifficulty::VERY_HARD);
                    printCameraParams();
                    break;
                case GLFW_KEY_0:
                    if (!devMode || runCompleted || cameraLabMode) break;
                    {
                        size_t targetLeft = finalTenThreshold();
                        size_t skipped = marmotSystem.deactivateExcess(targetLeft);
                        if (skipped > 0) {
                            rescuedMarmots += static_cast<int>(skipped);
                            hudBanner = "DEV: FINAL STRETCH TRIGGERED!";
                            hudBannerTimer = 3.0f;
                            cout << "Dev: skipped " << skipped << " marmots -> "
                                 << targetLeft << " left." << endl;
                        }
                    }
                    break;
                case GLFW_KEY_1:
                    if (!devMode) break;
                    // 1/2/3 let each flocking force be shown separately.
                    for (auto &f : flocks) f.separationEnabled = !f.separationEnabled;
                    if (!flocks.empty()) {
                        cout << "Separation: " << (flocks.front().separationEnabled ? "ON" : "OFF") << endl;
                    }
                    break;
                case GLFW_KEY_2:
                    if (!devMode) break;
                    for (auto &f : flocks) f.alignmentEnabled = !f.alignmentEnabled;
                    if (!flocks.empty()) {
                        cout << "Alignment: " << (flocks.front().alignmentEnabled ? "ON" : "OFF") << endl;
                    }
                    break;
                case GLFW_KEY_3:
                    if (!devMode) break;
                    for (auto &f : flocks) f.leaderFollowingEnabled = !f.leaderFollowingEnabled;
                    if (!flocks.empty()) {
                        cout << "Leader following: " << (flocks.front().leaderFollowingEnabled ? "ON" : "OFF") << endl;
                    }
                    break;
            }
        }
    }

    void mouseCallback(GLFWwindow *, int button, int action, int) override
    {
        if (action == GLFW_PRESS && button == GLFW_MOUSE_BUTTON_RIGHT &&
            !showStartOverlay && drivingMode && !boidOverview && !inTour) {
            chaseCamera.reset(difficulty == GameDifficulty::VERY_HARD);
        }
    }

    void cursorPosCallback(GLFWwindow *, double x, double y) override
    {
        // Skip the first mouse delta to prevent a jump when changing cameras.
        if (firstMouse) {
            lastMouseX = x;
            lastMouseY = y;
            firstMouse = false;
            return;
        }

        float deltaX = static_cast<float>(x - lastMouseX);
        float deltaY = static_cast<float>(lastMouseY - y); // Reverse Y so mouse up means look up.
        lastMouseX = x;
        lastMouseY = y;

        if (showStartOverlay || boidOverview || inTour) return;
        if (drivingMode) {
            chaseCamera.addMouseOrbit(-deltaX * mouseSensitivity * 0.85f,
                                      -deltaY * mouseSensitivity * 0.70f);
            return;
        }

        theta += deltaX * mouseSensitivity;
        // Limit pitch so the camera cannot flip over.
        phi = glm::clamp(phi + deltaY * mouseSensitivity,
                         radians(-80.0f), radians(80.0f));
    }

    void resizeCallback(GLFWwindow *, int width, int height) override
    {
        glViewport(0, 0, width, height);
    }

    shared_ptr<Program> makeProgram(const string &vertex, const string &fragment,
                                   bool textured)
    {
        auto shader = make_shared<Program>();
        shader->setVerbose(true);
        shader->setShaderNames(vertex, fragment);
        if (!shader->init()) throw runtime_error("Could not initialize scene shaders.");
        for (const char *name : {"P", "V", "M", "MatAmb", "MatDif", "MatSpec",
                                  "MatShine", "lightPos", "lightColor"}) {
            shader->addUniform(name);
        }
        shader->addAttribute("vertPos");
        shader->addAttribute("vertNor");
        if (textured) {
            shader->addUniform("Texture0");
            shader->addUniform("uvBoxScale");
            shader->addUniform("uvTileSize");
            shader->addAttribute("vertTex");
        }
        return shader;
    }

    shared_ptr<Texture> loadTexture(const string &path, GLint wrapMode = GL_REPEAT)
    {
        auto tex = make_shared<Texture>();
        tex->setFilename(path);
        tex->init();
        tex->setUnit(0);
        tex->setWrapModes(wrapMode, wrapMode);
        return tex;
    }

    float surfaceAt(float x, float z) const
    {
        return level.surfaceHeightAt(vec3(x, 0.0f, z), terrain);
    }

    int takeCarrySparks(float &carry, float deltaTime, float rate, int maxPerStep) const
    {
        carry += deltaTime * rate;
        int emitCount = static_cast<int>(carry);
        if (emitCount <= 0) return 0;
        carry -= static_cast<float>(emitCount);
        return std::min(emitCount, maxPerStep);
    }

    static string formatTime(float seconds)
    {
        int tenthsTotal = std::max(0, static_cast<int>(std::floor(seconds * 10.0f + 0.5f)));
        int mins = tenthsTotal / 600;
        int secs = (tenthsTotal / 10) % 60;
        int tenths = tenthsTotal % 10;
        char buf[24];
        std::snprintf(buf, sizeof(buf), "%d:%02d.%d", mins, secs, tenths);
        return string(buf);
    }

    void resetRoundState(bool clearHud)
    {
        health = 100;
        crashCooldown = 0.0f;
        outOfBoundsCooldown = 0.0f;
        boostPadCooldown = 0.0f;
        wasBoosting = false;
        damageFlashTimer = 0.0f;
        laserSystem.reset(flocks.size());
        meteorSystem.reset();
        marmotJetPool.clear();
        meteorTrailPool.clear();
        burstPool.clear();
        jumpSparks.clear();
        jetSpawnCarry = 0.0f;
        meteorTrailCarry = 0.0f;
        jumpJetTimer = 0.0f;
        jumpJetCarry = 0.0f;
        driftSparkCarry = 0.0f;
        if (clearHud) {
            hudBanner.clear();
            hudBannerTimer = 0.0f;
        }
    }

    size_t finalTenThreshold() const
    {
        return difficulty == GameDifficulty::NORMAL ? 9u : 10u;
    }

    bool isFinalTenActive() const
    {
        size_t activeNow = marmotSystem.activeCount();
        return activeNow <= finalTenThreshold() && (activeNow > 0 || !roofMarmotIndices.empty());
    }

    static const char *difficultyLabel(GameDifficulty mode)
    {
        switch (mode) {
            case GameDifficulty::NORMAL:    return "NORMAL";
            case GameDifficulty::HARD:      return "HARD";
            case GameDifficulty::VERY_HARD: return "VERY HARD";
        }
        return "NORMAL";
    }

    bool currentHasBest() const
    {
        switch (difficulty) {
            case GameDifficulty::NORMAL:    return hasBestNormal;
            case GameDifficulty::HARD:      return hasBestHard;
            case GameDifficulty::VERY_HARD: return hasBestVeryHard;
        }
        return false;
    }

    float currentBestTime() const
    {
        switch (difficulty) {
            case GameDifficulty::NORMAL:    return bestTimeNormal;
            case GameDifficulty::HARD:      return bestTimeHard;
            case GameDifficulty::VERY_HARD: return bestTimeVeryHard;
        }
        return 0.0f;
    }

    void recordBestTime(float elapsed)
    {
        float *slot = &bestTimeNormal;
        bool *has = &hasBestNormal;
        if (difficulty == GameDifficulty::HARD) {
            slot = &bestTimeHard;
            has = &hasBestHard;
        } else if (difficulty == GameDifficulty::VERY_HARD) {
            slot = &bestTimeVeryHard;
            has = &hasBestVeryHard;
        }
        if (!*has || elapsed < *slot) {
            *slot = elapsed;
            *has = true;
            newRecord = true;
        }
    }

    void printCameraParams() const
    {
        const ChaseCameraParams &p = chaseCamera.getParams();
        cout << "CamParams -> dist=" << p.distance
             << " pitchDeg=" << p.pitchDeg
             << " slopeFollow=" << p.slopeFollow
             << " lookAhead=" << p.lookAheadGain
             << " baseFov=" << p.baseFovDeg
             << " climbFovBoost=" << p.climbFovBoostDeg
             << " autoRecenter=" << (p.autoRecenter ? "ON" : "OFF") << endl;
    }

    void adjustCameraParam(int dir)
    {
        ChaseCameraParams p = chaseCamera.getParams();
        struct FloatSpec {
            float *field;
            float step;
            float lo;
            float hi;
        };
        FloatSpec specs[] = {
            {&p.distance,         0.5f,  6.0f,  20.0f},
            {&p.pitchDeg,         1.5f,  6.0f,  45.0f},
            {&p.slopeFollow,      0.05f, 0.0f,  1.30f},
            {&p.lookAheadGain,    0.05f, 0.0f,  1.00f},
            {&p.baseFovDeg,       2.0f,  35.0f, 75.0f},
            {&p.climbFovBoostDeg, 2.0f,  0.0f,  35.0f}
        };
        if (selectedCamParam >= 0 && selectedCamParam < 6) {
            FloatSpec &s = specs[selectedCamParam];
            *s.field = glm::clamp(*s.field + static_cast<float>(dir) * s.step, s.lo, s.hi);
        } else if (selectedCamParam == 6) {
            p.autoRecenter = !p.autoRecenter;
        }
        chaseCamera.setParams(p, selectedCamParam == 1);
        printCameraParams();
    }

    void setDevMode(bool enabled)
    {
        bool leavingCamLab = !enabled && cameraLabMode;
        devMode = enabled;
        if (!devMode) {
            cameraLabMode = false;
            drivingMode = true;
            boidOverview = false;
            inTour = false;
            boidsPaused = false;
            collisionEnabled = true;
        }
        if (leavingCamLab) {
            startFreshRun(true, worldSeed);
        }
        cout << "Dev mode: " << (devMode ? "ON" : "OFF") << endl;
    }

    void selectDifficulty(GameDifficulty nextMode)
    {
        bool wasLab = cameraLabMode;
        if (difficulty == nextMode && !wasLab) return;
        difficulty = nextMode;
        cameraLabMode = false;
        startFreshRun(true, worldSeed);
        cout << "Difficulty: " << difficultyLabel(difficulty) << endl;
    }

    void rebuildWorld(std::uint32_t seed)
    {
        worldSeed = seed;
        if (cameraLabMode) {
            terrain.generateCameraLab();
            terrain.gpuSetup();
            collision.worldBoundsMin = glm::vec2(-252.0f, -252.0f);
            collision.worldBoundsMax = glm::vec2(252.0f, 252.0f);
            collision.groundHeight = [this](float x, float z) {
                return terrain.heightAt(x, z);
            };
            level.buildCameraLab(AABB(moonRock->min, moonRock->max), rockCollisionTriangles,
                                 terrain, collision);
        } else {
            float hillScale = 1.0f;
            if (difficulty == GameDifficulty::HARD) {
                hillScale = 1.6f;
            } else if (difficulty == GameDifficulty::VERY_HARD) {
                hillScale = 3.6f;
            }
            terrain.generate(worldSeed, level.collectFlatZones(), 480.0f, 320, hillScale,
                             level.collectTerrainCraters(worldSeed, difficulty));
            terrain.gpuSetup();

            // Keep collision border out at the outer visual terrain skirt (~480),
            // while leaving anything past +-315 unblocked so OOB meteor strikes (plus passive ticks on Normal) punish crossing it.
            collision.worldBoundsMin = glm::vec2(-470.0f, -470.0f);
            collision.worldBoundsMax = glm::vec2(470.0f, 470.0f);
            collision.groundHeight = [this](float x, float z) {
                return terrain.heightAt(x, z);
            };
            level.build(AABB(moonRock->min, moonRock->max), rockCollisionTriangles,
                        terrain, collision, worldSeed, difficulty);
        }

        flocks.clear();
        flocks.resize(level.robotGroups.size());
        for (size_t i = 0; i < level.robotGroups.size(); ++i) {
            const auto &cfg = level.robotGroups[i];
            auto &group = flocks[i];
            group.setBounds(cfg.boundsMin, cfg.boundsMax);
            if (cfg.hasCustomSpawn) group.setSpawnBounds(cfg.spawnMin, cfg.spawnMax);
            group.setSurfaceHeight([this](float x, float z) { return surfaceAt(x, z); });
            group.setObstacles(level.rockObstacles);
            group.setBoxObstacles(collision.staticColliders);
            group.reset(cfg.count, cfg.seed);
        }
    }

    void startFreshRun(bool newSeed, std::uint32_t seed)
    {
        if (newSeed) {
            rebuildWorld(seed);
        } else {
            for (auto &f : flocks) f.reset();
        }
        vehicle.reset(level.carSpawnPosition, level.carSpawnYaw);
        carVisualUp = worldUp;
        chaseCamera.reset(difficulty == GameDifficulty::VERY_HARD);
        marmotSystem.reset(level.marmotPaths, [this](float x, float z) { return surfaceAt(x, z); });
        roofMarmotIndices.clear();
        rescuedMarmots = 0;
        runTimer = 0.0f;
        runStarted = false;
        newRecord = false;
        runCompleted = false;
        robotsSmashed = 0;
        hitsTaken = 0;
        fullDeliveries = 0;
        robotAnimationTime = 0.0f;
        resetRoundState(true);
        musicSystem.reset();
    }

    void init(const string &resources)
    {
        GLSL::checkVersion();
        glClearColor(0.025f, 0.03f, 0.055f, 1.0f);
        glEnable(GL_DEPTH_TEST);
        // Cull back faces, including the car's reversed outline faces.
        glEnable(GL_CULL_FACE);
        prog = makeProgram(resources + "/simple_vert.glsl",
                           resources + "/simple_frag.glsl", false);
        texProg = makeProgram(resources + "/tex_vert.glsl",
                              resources + "/tex_frag0.glsl", true);

        groundTexture = loadTexture(resources + "/moonDust.png");
        carTexture = loadTexture(resources + "/Car_Texture.png");
        marmotTexture = loadTexture(resources + "/marmot_texture.png", GL_CLAMP_TO_EDGE);
        jetpackTexture = loadTexture(resources + "/jetpack_texture.png");
        rocketTexture = loadTexture(resources + "/rocket_texture.png");

        struct StyleEntry {
            Material material;
            const char *filename;
            float tileSize;
            GLint wrap;
        };
        const StyleEntry styleEntries[] = {
            {BUILDING_WHITE,  "building_white_tex.png",  10.0f, GL_REPEAT},
            {BUILDING_DARK,   "building_dark_tex.png",   10.0f, GL_REPEAT},
            {BUILDING_BLUE,   "building_blue_tex.png",    8.0f, GL_REPEAT},
            {FACTORY_WALL,    "factory_wall_tex.png",    10.0f, GL_REPEAT},
            {FACTORY_ROOF,    "factory_roof_tex.png",     8.0f, GL_REPEAT},
            {FACTORY_DOOR,    "factory_door_tex.png",     0.0f, GL_CLAMP_TO_EDGE},
            {FACTORY_CHIMNEY, "factory_chimney_tex.png",  8.0f, GL_REPEAT},
            {ROAD,            "road_tex.png",             8.0f, GL_REPEAT},
            {TRACK,           "track_tex.png",            8.0f, GL_REPEAT},
            {BOOST_PAD,       "boost_pad_tex.png",        0.0f, GL_CLAMP_TO_EDGE},
            {PAD,             "pad_tex.png",              6.0f, GL_REPEAT}
        };
        for (const auto &entry : styleEntries) {
            surfaceStyles[entry.material] = {loadTexture(resources + "/" + entry.filename, entry.wrap),
                                             entry.tileSize};
        }

        hud.init(resources);
        musicSystem.init(resources);

        skyProg = make_shared<Program>();
        skyProg->setShaderNames(resources + "/sky_vert.glsl", resources + "/sky_frag.glsl");
        if (!skyProg->init()) throw runtime_error("Could not initialize sky shaders.");
        skyProg->addUniform("inversePV");
        skyProg->addUniform("Texture0");
        glGenVertexArrays(1, &skyVAO);

        skyTexture = loadTexture(resources + "/Blue Nebula 6 - 1024x1024.png");

        partProg = make_shared<Program>();
        partProg->setShaderNames(resources + "/spark_vert.glsl", resources + "/spark_frag.glsl");
        if (!partProg->init()) throw runtime_error("Could not initialize spark shaders.");
        for (const char *name : {"P", "V", "viewportHeight", "alphaTexture"}) partProg->addUniform(name);
        sparkTexture = loadTexture(resources + "/alpha.bmp", GL_CLAMP_TO_EDGE);
        sparks.gpuSetup();
        boostSparks.gpuSetup();
        marmotJetPool.gpuSetup();
        meteorTrailPool.gpuSetup();
        burstPool.gpuSetup();
        jumpSparks.gpuSetup();
    }

    shared_ptr<Shape> makeShape(tinyobj::shape_t &source)
    {
        auto mesh = make_shared<Shape>();
        mesh->createShape(source); // Also generates normals if the OBJ has none.
        mesh->measure();
        mesh->init();
        return mesh;
    }

    vector<tinyobj::shape_t> loadObj(const string &resources, const string &filename,
                                   vector<tinyobj::material_t> &materials)
    {
        vector<tinyobj::shape_t> shapes;
        materials.clear();
        string error;
        string materialDirectory = resources + "/";
        bool loaded = tinyobj::LoadObj(shapes, materials, error,
                                      (resources + "/" + filename).c_str(),
                                      materialDirectory.c_str());
        if (!loaded || shapes.empty()) {
            throw runtime_error("Could not load " + filename + ": " + error);
        }
        if (!error.empty()) cerr << error << endl;
        return shapes;
    }

    mat4 loadProp(const string &resources, const string &filename,
                  vector<shared_ptr<Shape>> &parts, float height, bool zUp)
    {
        vector<tinyobj::material_t> materials;
        auto shapes = loadObj(resources, filename, materials);
        vec3 minimum(numeric_limits<float>::max());
        vec3 maximum(-numeric_limits<float>::max());
        // Measure parts together to preserve their placement within the model.
        for (auto &source : shapes) {
            if (source.mesh.indices.empty()) continue;
            // Keep the UVs from the model's texture layout.
            auto mesh = makeShape(source);
            minimum = glm::min(minimum, mesh->min);
            maximum = glm::max(maximum, mesh->max);
            parts.push_back(mesh);
        }
        int upAxis = zUp ? 2 : 1;
        float sourceHeight = maximum[upAxis] - minimum[upAxis];
        if (parts.empty() || sourceHeight <= 0.0f) {
            throw runtime_error("Invalid model dimensions: " + filename);
        }
        // Put the model's feet at the origin and scale it to the requested height.
        vec3 bottomCenter = 0.5f * (minimum + maximum);
        bottomCenter[upAxis] = minimum[upAxis];
        mat4 transform = scale(mat4(1.0f), vec3(height / sourceHeight));
        transform = translate(transform, -bottomCenter);
        // Convert Z-up models to the scene's Y-up coordinates.
        if (zUp) transform = rotate(mat4(1.0f), radians(-90.0f), vec3(1, 0, 0)) * transform;
        return transform;
    }

    void initGeom(const string &resources)
    {
        vector<tinyobj::material_t> materials;
        auto shapes = loadObj(resources, "moonRockNoNormals.obj", materials);
        moonRock = makeShape(shapes[0]);
        rockCollisionTriangles.clear();
        const auto &rockMesh = shapes[0].mesh;
        for (unsigned int index : rockMesh.indices) {
            rockCollisionTriangles.emplace_back(rockMesh.positions[3 * index],
                                                 rockMesh.positions[3 * index + 1],
                                                 rockMesh.positions[3 * index + 2]);
        }
        shapes = loadObj(resources, "cube.obj", materials);
        cube = makeShape(shapes[0]);

        shapes = loadObj(resources, "hondafit.obj", materials);
        carLocalBounds = AABB(vec3(numeric_limits<float>::max()),
                              vec3(-numeric_limits<float>::max()));
        // Keep every car part returned by the OBJ loader.
        for (auto &source : shapes) {
            if (source.mesh.indices.empty()) continue;
            // Keep the exported UVs for the car texture.
            auto mesh = makeShape(source);
            carLocalBounds.min = glm::min(carLocalBounds.min, mesh->min);
            carLocalBounds.max = glm::max(carLocalBounds.max, mesh->max);
            Material material = RUBBER;
            int id = source.mesh.material_ids.empty() ? -1 : source.mesh.material_ids[0];
            if (id >= 0 && id < static_cast<int>(materials.size())) {
                const string &name = materials[id].name;
                if (name == "Body_Color" || name == "body.019") material = PAINT;
                else if (name == "Outer_Rim" || name == "Inner_Rim") material = METAL;
            }
            car.push_back({mesh, material});
        }
        if (car.empty()) throw runtime_error("The car OBJ contains no triangles.");
        vehicle.setLocalBounds(carLocalBounds);
        // Marmot export is Y-up; display it at 1.8 units tall.
        marmotTransform = loadProp(resources, "marmot.obj", marmot, 1.8f, false);

        jetpack.clear();
        auto jetShapes = loadObj(resources, "jetpack.obj", materials);
        for (auto &source : jetShapes) {
            if (source.mesh.indices.empty()) continue;
            jetpack.push_back(makeShape(source));
        }
        if (jetpack.empty()) throw runtime_error("jetpack.obj contains no triangles.");

        rocket.clear();
        auto rocketShapes = loadObj(resources, "rocket.obj", materials);
        for (auto &source : rocketShapes) {
            if (source.mesh.indices.empty()) continue;
            rocket.push_back(makeShape(source));
        }
        if (rocket.empty()) throw runtime_error("rocket.obj contains no triangles.");

        startFreshRun(true, 4710u);
    }

    void setMaterial(const shared_ptr<Program> &shader, Material material)
    {
        vec3 ambient, diffuse, specular;
        float shine;
        switch (material) {
            case PAINT: // Glossy blue paint; M switches its shade.
                ambient = darkPaint ? vec3(0.015f, 0.025f, 0.06f) : vec3(0.035f, 0.065f, 0.12f);
                diffuse = darkPaint ? vec3(0.025f, 0.09f, 0.3f) : vec3(0.08f, 0.32f, 0.8f);
                specular = vec3(0.8f); shine = 64.0f;
                break;
            case ROCK: // Dull rock with a broad, faint highlight.
                ambient = vec3(0.08f, 0.075f, 0.07f); diffuse = vec3(0.38f, 0.35f, 0.32f);
                specular = vec3(0.035f); shine = 4.0f;
                break;
            case PAD: // Orange painted landing pad and safety curbs.
                ambient = vec3(0.30f); diffuse = vec3(0.90f);
                specular = vec3(0.25f); shine = 24.0f;
                break;
            case GROUND:
                ambient = vec3(0.18f); diffuse = vec3(0.7f);
                specular = vec3(0.025f); shine = 4.0f;
                break;
            case RUBBER:
                ambient = vec3(0.028f); diffuse = vec3(0.055f);
                specular = vec3(0.08f); shine = 8.0f;
                break;
            case METAL:
                ambient = vec3(0.12f); diffuse = vec3(0.55f);
                specular = vec3(0.8f); shine = 80.0f;
                break;
            case SUIT: // White astronaut stand-in.
                ambient = vec3(0.16f, 0.17f, 0.19f); diffuse = vec3(0.72f, 0.76f, 0.82f);
                specular = vec3(0.25f); shine = 24.0f;
                break;
            case MARMOT:
                // Use neutral material colors because the texture supplies the fur color.
                ambient = vec3(0.3f); diffuse = vec3(0.9f);
                specular = vec3(0.04f); shine = 8.0f;
                break;
            case BUILDING_DARK:
                ambient = vec3(0.28f); diffuse = vec3(0.86f);
                specular = vec3(0.45f); shine = 48.0f;
                break;
            case BUILDING_BLUE:
                ambient = vec3(0.26f); diffuse = vec3(0.88f);
                specular = vec3(0.65f, 0.75f, 0.80f); shine = 64.0f;
                break;
            case BUILDING_WHITE:
                ambient = vec3(0.28f); diffuse = vec3(0.92f);
                specular = vec3(0.35f); shine = 32.0f;
                break;
            case TRACK:
                ambient = vec3(0.24f); diffuse = vec3(0.82f);
                specular = vec3(0.04f); shine = 6.0f;
                break;
            case ROAD:
                ambient = vec3(0.25f); diffuse = vec3(0.85f);
                specular = vec3(0.05f); shine = 8.0f;
                break;
            case ROBOT:
                ambient = vec3(0.025f, 0.22f, 0.22f); diffuse = vec3(0.08f, 0.85f, 0.75f);
                specular = vec3(0.65f); shine = 32.0f;
                break;
            case LEADER:
                ambient = vec3(0.30f, 0.16f, 0.015f); diffuse = vec3(1.0f, 0.65f, 0.04f);
                specular = vec3(0.8f); shine = 48.0f;
                break;
            case LASER:
                ambient = vec3(0.95f, 0.10f, 0.08f); diffuse = vec3(1.0f, 0.25f, 0.15f);
                specular = vec3(1.0f, 0.8f, 0.7f); shine = 64.0f;
                break;
            case LASER_WARN:
                ambient = vec3(0.85f, 0.28f, 0.05f); diffuse = vec3(1.0f, 0.45f, 0.12f);
                specular = vec3(0.8f); shine = 32.0f;
                break;
            case BOOST_PAD:
                ambient = vec3(0.62f); diffuse = vec3(0.95f);
                specular = vec3(0.85f); shine = 64.0f;
                break;
            case FACTORY_WALL:
                ambient = vec3(0.28f); diffuse = vec3(0.88f);
                specular = vec3(0.32f); shine = 28.0f;
                break;
            case FACTORY_ROOF:
                ambient = vec3(0.26f); diffuse = vec3(0.86f);
                specular = vec3(0.45f); shine = 40.0f;
                break;
            case FACTORY_DOOR:
                ambient = vec3(0.28f); diffuse = vec3(0.88f);
                specular = vec3(0.25f); shine = 20.0f;
                break;
            case FACTORY_CHIMNEY:
                ambient = vec3(0.26f); diffuse = vec3(0.85f);
                specular = vec3(0.40f); shine = 36.0f;
                break;
        }
        glUniform3fv(shader->getUniform("MatAmb"), 1, value_ptr(ambient));
        glUniform3fv(shader->getUniform("MatDif"), 1, value_ptr(diffuse));
        glUniform3fv(shader->getUniform("MatSpec"), 1, value_ptr(specular));
        glUniform1f(shader->getUniform("MatShine"), shine);
    }

    void setFrame(const shared_ptr<Program> &shader, const mat4 &projection,
                  const mat4 &view)
    {
        shader->bind();
        glUniformMatrix4fv(shader->getUniform("P"), 1, GL_FALSE, value_ptr(projection));
        glUniformMatrix4fv(shader->getUniform("V"), 1, GL_FALSE, value_ptr(view));
        glUniform3fv(shader->getUniform("lightPos"), 1, value_ptr(lightPosition));
        glUniform3f(shader->getUniform("lightColor"), 1.0f, 1.0f, 1.0f);
    }

    void drawMesh(const shared_ptr<Shape> &mesh, const mat4 &model, Material material)
    {
        setMaterial(prog, material);
        glUniformMatrix4fv(prog->getUniform("M"), 1, GL_FALSE, value_ptr(model));
        mesh->draw(prog);
    }

    void drawRobots()
    {
        // Body, head, and limbs share the robot's position and heading.
        for (size_t g = 0; g < flocks.size(); ++g) {
            const auto &robots = flocks[g].getBoids();
            for (size_t i = 0; i < robots.size(); ++i) {
                const auto &robot = robots[i];
                float heading = atan2(robot.velocity.x, robot.velocity.z);
                float robotScale = (i == 0) ? 1.50f : 1.30f;
                mat4 root = translate(mat4(1.0f), robot.position - vec3(0, 1.1f, 0)) *
                            rotate(mat4(1.0f), heading, worldUp) *
                            scale(mat4(1.0f), vec3(robotScale));
                Material material = i == 0 ? LEADER : ROBOT;
                auto part = [&](const mat4 &frame, vec3 center, vec3 size, Material surface) {
                    drawMesh(cube, translate(frame, center) * scale(mat4(1.0f), size), surface);
                };
                part(root, vec3(0, 1.15f, 0), vec3(0.9f, 1.0f, 0.55f), material);

                mat4 headFrame = root;
                bool leaderCharging = false;
                if (i == 0) {
                    float aimYaw = 0.0f;
                    if (laserSystem.getLeaderAimYaw(g, aimYaw)) {
                        float relYaw = std::remainder(aimYaw - heading, 2.0f * 3.14159265f);
                        headFrame = rotate(root, relYaw, worldUp);
                    }
                    leaderCharging = laserSystem.isLeaderCharging(g);
                }
                part(headFrame, vec3(0, 1.9f, 0), vec3(0.7f, 0.6f, 0.6f), material);
                Material visorMat = RUBBER;
                vec3 visorSize(0.5f, 0.16f, 0.04f);
                if (leaderCharging) {
                    visorMat = laserSystem.hasTelegraph(g) ? LASER : LASER_WARN;
                    visorSize = vec3(0.58f, 0.22f, 0.08f);
                }
                part(headFrame, vec3(0, 1.95f, 0.31f), visorSize, visorMat);
                // Offset the walking cycle so the robots do not all step together.
                float gait = 0.35f * sin(robotAnimationTime * 6.0f + float(i + g * 5) * 0.7f);
                for (float side : {-1.0f, 1.0f}) {
                    mat4 leg = translate(root, vec3(side * 0.25f, 0.65f, 0));
                    leg = rotate(leg, side * gait, vec3(1, 0, 0));
                    leg = translate(leg, vec3(0, -0.325f, 0));
                    drawMesh(cube, scale(leg, vec3(0.32f, 0.65f, 0.4f)), material);
                    mat4 arm = translate(root, vec3(side * 0.65f, 1.5f, 0));
                    arm = rotate(arm, -side * gait, vec3(1, 0, 0));
                    arm = translate(arm, vec3(0, -0.45f, 0));
                    drawMesh(cube, scale(arm, vec3(0.25f, 0.9f, 0.3f)), material);
                }
            }
        }
    }

    void drawLasers()
    {
        auto surface = [this](float x, float z) {
            return level.surfaceHeightAt(vec3(x, 0.0f, z), terrain);
        };
        for (const auto &beam : laserSystem.collectRenderables(flocks, surface)) {
            mat4 model = translate(mat4(1.0f), beam.center) *
                         rotate(mat4(1.0f), beam.yaw, worldUp) *
                         rotate(mat4(1.0f), beam.pitch, vec3(1.0f, 0.0f, 0.0f)) *
                         scale(mat4(1.0f), beam.scale);
            drawMesh(cube, model, beam.warning ? LASER_WARN : LASER);
        }
    }

    void draw2dMarker(int width, int height, const mat4 &projection, const mat4 &view,
                      const vec3 &worldAnchor, const vec4 &color, const vec4 &outlineColor,
                      float scaleFactor) const
    {
        constexpr float marginX = 48.0f;
        constexpr float marginTop = 44.0f;
        constexpr float marginBottom = 42.0f;
        const float halfSize = 12.0f * scaleFactor;
        const float border = 3.5f * scaleFactor;
        const float coreHalf = 3.5f * scaleFactor;
        const float cx = width * 0.5f;
        const float cy = height * 0.5f;

        // Project 3D world point to 2D screen pixels. If the marker is behind the camera (viewPos.z >= -0.1)
        // or outside the margins, project along screen center direction onto the edge border box.
        vec4 viewPos = view * vec4(worldAnchor, 1.0f);
        float sx = cx;
        float sy = cy;
        bool onScreen = false;
        if (viewPos.z < -0.1f) {
            vec4 clip = projection * viewPos;
            if (std::abs(clip.w) > 0.0001f) {
                sx = ((clip.x / clip.w) * 0.5f + 0.5f) * width;
                sy = (0.5f - (clip.y / clip.w) * 0.5f) * height;
                onScreen = sx >= marginX && sx <= width - marginX &&
                           sy >= marginTop && sy <= height - marginBottom;
            }
        }

        if (!onScreen) {
            // Clamp off-screen or behind-camera markers to the viewport border.
            float dirX = viewPos.z < -0.1f ? (sx - cx) : viewPos.x;
            float dirY = viewPos.z < -0.1f ? (sy - cy) : -viewPos.y;
            if (std::abs(dirX) < 0.0001f && std::abs(dirY) < 0.0001f) dirY = 1.0f;
            float tx = std::abs(dirX) > 1e-5f
                ? ((dirX > 0.0f ? (width - marginX - cx) : (cx - marginX)) / std::abs(dirX))
                : 1e9f;
            float ty = std::abs(dirY) > 1e-5f
                ? ((dirY > 0.0f ? (height - marginBottom - cy) : (cy - marginTop)) / std::abs(dirY))
                : 1e9f;
            float s = std::min(tx, ty);
            sx = cx + dirX * s;
            sy = cy + dirY * s;
            if (sx < 944.0f && sy < 136.0f) {
                sy = 136.0f;
            }
        }

        float size = halfSize * 2.0f;
        float pad = 2.0f;
        hud.drawBox(sx - halfSize - pad, sy - halfSize - pad, size + pad * 2.0f, size + pad * 2.0f, outlineColor);
        hud.drawBox(sx - halfSize, sy - halfSize, size, size, color);
        hud.drawBox(sx - halfSize + border, sy - halfSize + border,
                    size - border * 2.0f, size - border * 2.0f, outlineColor);
        hud.drawBox(sx - coreHalf, sy - coreHalf, coreHalf * 2.0f, coreHalf * 2.0f, color);

        if (onScreen) {
            constexpr float tickW = 4.0f;
            constexpr float tickH = 8.0f;
            hud.drawBox(sx - tickW * 0.5f - 1.0f, sy + halfSize, tickW + 2.0f, tickH + 2.0f, outlineColor);
            hud.drawBox(sx - tickW * 0.5f, sy + halfSize + 1.0f, tickW, tickH, color);
        }
    }

    void draw2dMarmotMarkers(int width, int height, const mat4 &projection,
                             const mat4 &view, const vec3 &carPos, bool finalTen) const
    {
        if (!roofMarmotIndices.empty()) {
            const vec4 darkOrange(0.14f, 0.05f, 0.01f, 0.88f);
            const vec4 brightOrange(1.0f, 0.56f, 0.08f, 0.98f);
            draw2dMarker(width, height, projection, view,
                         level.carSpawnPosition + vec3(0.0f, 3.0f, 0.0f),
                         brightOrange, darkOrange, 1.2f);
        }

        if (static_cast<int>(roofMarmotIndices.size()) >= maxRoofMarmots) return;
        constexpr float indicatorRangeSq = 65.0f * 65.0f;
        const vec4 darkOutline(0.01f, 0.08f, 0.02f, 0.86f);
        const vec4 brightGreen(0.18f, 1.0f, 0.34f, 0.98f);

        for (const auto &m : marmotSystem.getMarmots()) {
            if (!m.active) continue;
            float dxW = m.position.x - carPos.x;
            float dzW = m.position.z - carPos.z;
            float distSqXZ = dxW * dxW + dzW * dzW;
            if (!finalTen && distSqXZ > indicatorRangeSq) continue;
            draw2dMarker(width, height, projection, view,
                         m.position + vec3(0.0f, 2.5f, 0.0f),
                         brightGreen, darkOutline, 1.0f);
        }
    }

    void drawSky(const mat4 &projection, const mat4 &view)
    {
        // Ignore translation so the sky stays distant while the view rotates.
        mat4 inversePV = inverse(projection * mat4(mat3(view)));
        skyProg->bind();
        glUniformMatrix4fv(skyProg->getUniform("inversePV"), 1, GL_FALSE, value_ptr(inversePV));
        skyTexture->bind(skyProg->getUniform("Texture0"));
        // Keep the sky behind the scene without writing depth.
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glBindVertexArray(skyVAO);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);
        skyTexture->unbind();
        skyProg->unbind();
    }

    vec3 carForward() const
    {
        return vehicle.forward();
    }

    bool hasAnyRobots() const
    {
        for (const auto &f : flocks) {
            if (!f.getBoids().empty()) return true;
        }
        return false;
    }

    vec3 sparkSource() const
    {
        for (const auto &f : flocks) {
            if (f.getBoids().empty()) continue;
            const auto &leader = f.getBoids().front();
            vec3 forward = normalize(leader.velocity);
            vec3 side(forward.z, 0.0f, -forward.x);
            // Place the source at the scaled leader's shoulder, rotated with its heading.
            return leader.position + side * 0.98f + vec3(0, 1.15f, 0);
        }
        return vec3(0.0f);
    }

    void updateCar(float deltaTime)
    {
        CarInput input;
        input.throttle = float(keys[GLFW_KEY_W]) - float(keys[GLFW_KEY_S]);
        input.steering = float(keys[GLFW_KEY_A]) - float(keys[GLFW_KEY_D]);
        input.boost = keys[GLFW_KEY_LEFT_SHIFT] || keys[GLFW_KEY_RIGHT_SHIFT];
        input.handbrake = keys[GLFW_KEY_SPACE];
        input.jump = keys[GLFW_KEY_V];
        if (!runStarted && (input.throttle != 0.0f || input.steering != 0.0f ||
                            input.boost || input.handbrake || input.jump)) {
            runStarted = true;
        }
        vehicle.update(deltaTime, input, collision,
                       [this](const vec3 &position) {
                           return level.surfaceHeightAt(position, terrain);
                       },
                       collisionEnabled);
    }

    void explodeRobot(const vec3 &position, int sparkCount = 90)
    {
        // Emit into the shared burst pool to avoid runtime VAO/VBO churn.
        burstPool.emitBurstAt(position, sparkCount, ParticleStyle::BURST);
    }

    void applyCarDamage(int amount, const string &banner, float duration)
    {
        if (runCompleted) return;
        ++hitsTaken;
        damageFlashTimer = damageFlashDuration;
        health = std::max(0, health - amount);
        if (health == 0) {
            explodeRobot(vehicle.getPosition() + vec3(0.0f, 1.0f, 0.0f));
            vehicle.reset(level.carSpawnPosition, level.carSpawnYaw);
            carVisualUp = worldUp;
            chaseCamera.snapViewOnly();
            for (size_t idx : roofMarmotIndices) {
                marmotSystem.restore(idx);
            }
            roofMarmotIndices.clear();
            runTimer += 60.0f;
            resetRoundState(false);
            hudBanner = "OUT OF HEALTH! +1:00 PENALTY! RESPAWNED AT PAD!";
            hudBannerTimer = 4.0f;
        } else {
            hudBanner = banner;
            hudBannerTimer = duration;
        }
    }

    void stepSimulation(float deltaTime, bool driving)
    {
        auto surface = [this](float x, float z) { return surfaceAt(x, z); };
        float remaining = deltaTime;
        while (remaining > 0.000001f) {
            float h = std::min(remaining, 1.0f / 120.0f);
            for (auto &f : flocks) {
                if (!boidsPaused) f.update(h);
            }
            marmotSystem.update(h, surface);
            if (driving) {
                updateCar(h);
                bool boostingNow = vehicle.isBoosting();
                if (boostingNow && !wasBoosting) {
                    musicSystem.playBoost();
                }
                wasBoosting = boostingNow;
                float camYawKey = float(keys[GLFW_KEY_LEFT]) - float(keys[GLFW_KEY_RIGHT]);
                // Match FPS/mouse-look vertical sign: Down raises camera overhead, Up lowers angle toward sky.
                float camPitchKey = float(keys[GLFW_KEY_DOWN]) - float(keys[GLFW_KEY_UP]);
                chaseCamera.addKeyOrbit(camYawKey, camPitchKey, h);
                if (vehicle.consumeJump()) {
                    jumpSparks.emitBurstAt(vehicle.getPosition() + vec3(0.0f, 0.25f, 0.0f),
                                           55, ParticleStyle::ROCKET_JUMP);
                    jumpJetTimer = 0.24f;
                }
            }
            if (!boidsPaused && !cameraLabMode) {
                laserSystem.update(h, flocks, vehicle.getPosition(),
                                   driving && collisionEnabled, collision, surface, collisionEnabled);
                if (laserSystem.consumeShotFired()) {
                    musicSystem.playLaser();
                }
                if (driving && collisionEnabled) {
                    OrientedBox carBounds = vehicle.boundsAt(vehicle.getPosition(), vehicle.getYaw());
                    vec3 laserHitPos;
                    if (laserSystem.consumeCarHit(carBounds, surface, laserHitPos)) {
                        explodeRobot(laserHitPos);
                        musicSystem.playCrash();
                        applyCarDamage(10, "LASER HIT! -10 HP", 2.5f);
                    }
                }
                float totalCount = std::max(1.0f, static_cast<float>(marmotSystem.totalCount()));
                float savedProgress = static_cast<float>(rescuedMarmots) / totalCount;
                vec3 carPosNow = vehicle.getPosition();
                bool carOutOfBounds = driving &&
                    std::max(std::abs(carPosNow.x), std::abs(carPosNow.z)) > 315.0f;
                bool finalTen = isFinalTenActive();
                bool fastEscalation = (difficulty == GameDifficulty::NORMAL);

                vector<vec3> meteorImpacts;
                meteorSystem.update(h, surface, meteorImpacts, savedProgress,
                                    carPosNow, vehicle.getVelocity(), carOutOfBounds,
                                    finalTen, &collision, fastEscalation);
                for (const vec3 &impact : meteorImpacts) {
                    explodeRobot(impact, 36);
                }
                if (driving && collisionEnabled) {
                    OrientedBox carBounds = vehicle.boundsAt(vehicle.getPosition(), vehicle.getYaw());
                    vec3 meteorHitPos;
                    int meteorDamage = 10;
                    if (meteorSystem.consumeCarHit(carBounds, meteorHitPos, meteorDamage)) {
                        explodeRobot(meteorHitPos);
                        musicSystem.playCrash();
                        vehicle.applyObstacleImpact(meteorHitPos);
                        applyCarDamage(meteorDamage,
                                       "METEOR HIT! -" + to_string(meteorDamage) + " HP", 2.5f);
                    }
                }
            }
            if (collisionEnabled) {
                OrientedBox carBounds = vehicle.boundsAt(vehicle.getPosition(), vehicle.getYaw());
                bool smashedRobot = false;
                for (auto &f : flocks) {
                    for (const auto &position : f.destroyInContact(carBounds)) {
                        explodeRobot(position);
                        ++robotsSmashed;
                        vehicle.addBoost(25.0f);
                        smashedRobot = true;
                    }
                }
                if (smashedRobot) {
                    musicSystem.playCrash();
                }
            }
            if (driving) {
                OrientedBox carBounds = vehicle.boundsAt(vehicle.getPosition(), vehicle.getYaw());
                if (static_cast<int>(roofMarmotIndices.size()) < maxRoofMarmots) {
                    vec3 hitPos;
                    size_t taggedIndex = 0;
                    if (marmotSystem.tagOne(carBounds, hitPos, &taggedIndex)) {
                        explodeRobot(hitPos);
                        musicSystem.playCollect(1.0f);
                        roofMarmotIndices.push_back(taggedIndex);
                        int roofCount = static_cast<int>(roofMarmotIndices.size());
                        hudBanner = roofCount >= maxRoofMarmots
                            ? "ROOF FULL (3/3)! RETURN TO ORANGE PAD!"
                            : "ROOF: " + to_string(roofCount) + "/3! GRAB MORE OR GO TO PAD!";
                        hudBannerTimer = 4.0f;
                    }
                } else if (collisionEnabled) {
                    for (const auto &marmotPos : marmotSystem.findContacts(carBounds)) {
                        vehicle.collideWithMover(
                            marmotPos, collision,
                            [this](const vec3 &pos) { return level.surfaceHeightAt(pos, terrain); },
                            collisionEnabled);
                        if (crashCooldown <= 0.0f) {
                            crashCooldown = 0.75f;
                            musicSystem.playCrash();
                            applyCarDamage(5, "ROOF FULL! -5 HP! GO TO PAD!", 3.0f);
                        }
                    }
                }
                if (!roofMarmotIndices.empty() && level.isOnLandingPad(vehicle.getPosition())) {
                    int savedBatch = static_cast<int>(roofMarmotIndices.size());
                    rescuedMarmots += savedBatch;
                    roofMarmotIndices.clear();
                    explodeRobot(vehicle.getPosition() + vec3(0.0f, 1.8f, 0.0f));
                    musicSystem.playCollect(1.25f);
                    bool fullStack = (savedBatch >= maxRoofMarmots);
                    if (fullStack) {
                        ++fullDeliveries;
                        health = std::min(100, health + 15);
                    }
                    if (marmotSystem.activeCount() == 0) {
                        runCompleted = true;
                        recordBestTime(runTimer);
                        hudBanner = newRecord
                            ? "ALL " + to_string(marmotSystem.totalCount()) + " MARMOTS SAVED! NEW RECORD!"
                            : "ALL " + to_string(marmotSystem.totalCount()) + " MARMOTS SAVED! GREAT JOB!";
                        hudBannerTimer = 4.0f;
                    } else if (fullStack) {
                        hudBanner = "3/3 STACK BONUS! +15 HP! CHASE MORE!";
                        hudBannerTimer = 3.5f;
                    } else {
                        hudBanner = savedBatch == 1 ? "MARMOT SAVED! CHASE THE NEXT ONE!"
                                                   : to_string(savedBatch) + " MARMOTS SAVED! CHASE MORE!";
                        hudBannerTimer = 3.5f;
                    }
                }
            }
            remaining -= h;
        }

        if (crashCooldown > 0.0f) crashCooldown = std::max(0.0f, crashCooldown - deltaTime);
        if (driving && collisionEnabled && vehicle.consumeImpact() && crashCooldown <= 0.0f) {
            crashCooldown = 0.75f;
            musicSystem.playCrash();
            applyCarDamage(5, "HIT OBSTACLE! -5 HP", 2.0f);
        }
        if (outOfBoundsCooldown > 0.0f) {
            outOfBoundsCooldown = std::max(0.0f, outOfBoundsCooldown - deltaTime);
        }
        if (boostPadCooldown > 0.0f) {
            boostPadCooldown = std::max(0.0f, boostPadCooldown - deltaTime);
        }
        if (driving && boostPadCooldown <= 0.0f && level.isOnBoostPad(vehicle.getPosition())) {
            boostPadCooldown = 0.85f;
            vehicle.applyBoostPad();
            wasBoosting = true;
            musicSystem.playBoost();
            if (hudBannerTimer <= 0.0f) {
                hudBanner = "BOOST PAD! +SPEED +FUEL!";
                hudBannerTimer = 1.2f;
            }
        }
        vec3 boundCheck = vehicle.getPosition();
        if (!cameraLabMode && driving &&
            std::max(std::abs(boundCheck.x), std::abs(boundCheck.z)) > 315.0f) {
            if (difficulty == GameDifficulty::NORMAL) {
                if (outOfBoundsCooldown <= 0.0f) {
                    outOfBoundsCooldown = 0.45f;
                    applyCarDamage(15, "OUT OF BOUNDS! -15 HP! METEOR STRIKE INCOMING!", 1.2f);
                } else if (hudBanner.empty()) {
                    hudBanner = "OUT OF BOUNDS! TURN BACK!";
                    hudBannerTimer = 0.3f;
                }
            } else if (hudBanner.empty()) {
                hudBanner = "OUT OF BOUNDS! METEOR STRIKE INCOMING!";
                hudBannerTimer = 0.4f;
            }
        }
        if (hudBannerTimer > 0.0f) {
            hudBannerTimer = std::max(0.0f, hudBannerTimer - deltaTime);
            if (hudBannerTimer <= 0.0f) hudBanner.clear();
        }
        if (damageFlashTimer > 0.0f) {
            damageFlashTimer = std::max(0.0f, damageFlashTimer - deltaTime);
        }
        if (runStarted && !runCompleted) runTimer += deltaTime;
        bool musicFinalTen = runCompleted || isFinalTenActive();
        musicSystem.update(deltaTime, musicFinalTen);
        if (!boidsPaused) robotAnimationTime += deltaTime;

        if (devMode) {
            if (keys[GLFW_KEY_Q]) lightPosition.x -= 10.0f * deltaTime;
            if (keys[GLFW_KEY_E]) lightPosition.x += 10.0f * deltaTime;
        }
    }

    mat4 computeCameraView(float deltaTime)
    {
        if (boidOverview) {
            return lookAt(vec3(-190, 185, 260), vec3(0, 10, -5), worldUp);
        }
        if (inTour && !tourSplines.empty()) {
            tourSplines[currentTourSegment].update(deltaTime);
            cameraPosition = tourSplines[currentTourSegment].getPosition();
            if (tourSplines[currentTourSegment].isDone()) {
                if (++currentTourSegment >= tourSplines.size()) initTour();
            }
            if (keys[GLFW_KEY_W] || keys[GLFW_KEY_S] || keys[GLFW_KEY_A] || keys[GLFW_KEY_D] ||
                keys[GLFW_KEY_SPACE] || keys[GLFW_KEY_LEFT_SHIFT]) {
                inTour = false;
            }
            return lookAt(cameraPosition, tourLookAt, worldUp);
        }
        if (drivingMode) {
            ChaseCameraOutput cam = chaseCamera.update(
                deltaTime, vehicle.getPosition(), vehicle.getYaw(), vehicle.getSpeed(),
                difficulty == GameDifficulty::VERY_HARD,
                [this](float x, float z) { return terrain.heightAt(x, z); },
                collision.staticColliders);
            cameraPosition = cam.eye;
            return cam.view;
        }

        vec3 cameraDirection(cos(theta) * cos(phi), sin(phi), sin(theta) * cos(phi));
        vec3 rightVec = normalize(cross(cameraDirection, worldUp));
        float moveSpeed = keys[GLFW_KEY_LEFT_SHIFT] ? 32.0f : 16.0f;
        vec3 moveDelta(0.0f);
        if (keys[GLFW_KEY_W]) moveDelta += cameraDirection;
        if (keys[GLFW_KEY_S]) moveDelta -= cameraDirection;
        if (keys[GLFW_KEY_D]) moveDelta += rightVec;
        if (keys[GLFW_KEY_A]) moveDelta -= rightVec;
        if (keys[GLFW_KEY_SPACE]) moveDelta += worldUp;
        if (keys[GLFW_KEY_LEFT_CONTROL]) moveDelta -= worldUp;
        if (length(moveDelta) > 0.0001f) {
            vec3 desiredPos = cameraPosition + normalize(moveDelta) * (moveSpeed * deltaTime);
            cameraPosition = collisionEnabled
                ? collision.resolveMovement(cameraPosition, desiredPos, 0.6f)
                : desiredPos;
        }
        return lookAt(cameraPosition, cameraPosition + cameraDirection, worldUp);
    }

    void updateParticles(float deltaTime, const mat4 &view)
    {
        sparks.setSource(sparkSource());
        sparks.setCamera(view);
        sparks.update(deltaTime, keys[GLFW_KEY_K] && hasAnyRobots());

        boostSparks.setSource(vehicle.getPosition() - carForward() * (carLocalBounds.max.z + 0.1f)
                              + vec3(0, 0.4f, 0));
        boostSparks.setCamera(view);
        boostSparks.update(deltaTime, vehicle.isBoosting());

        if (vehicle.isDrifting()) {
            if (int emit = takeCarrySparks(driftSparkCarry, deltaTime, 70.0f, 5)) {
                vec3 fwd = carForward();
                vec3 side = normalize(cross(fwd, worldUp));
                vec3 rearCenter = vehicle.getPosition() - fwd * (carLocalBounds.max.z * 0.78f) + vec3(0, 0.18f, 0);
                float halfAxle = carLocalBounds.max.x * 0.78f;
                for (float s : {-1.0f, 1.0f}) {
                    burstPool.emitBurstAt(rearCenter + side * (s * halfAxle), emit, ParticleStyle::DRIFT_SMOKE);
                }
            }
        } else {
            driftSparkCarry = 0.0f;
        }

        if (jumpJetTimer > 0.0f) {
            jumpJetTimer = std::max(0.0f, jumpJetTimer - deltaTime);
            if (int emit = takeCarrySparks(jumpJetCarry, deltaTime, 90.0f, 6)) {
                vec3 underCar = vehicle.getPosition() - carForward() * 0.35f + vec3(0.0f, 0.2f, 0.0f);
                jumpSparks.emitBurstAt(underCar, emit, ParticleStyle::ROCKET_JUMP);
            }
        } else {
            jumpJetCarry = 0.0f;
        }
        jumpSparks.setCamera(view);
        jumpSparks.update(deltaTime, false);

        if (int emitPerMarmot = takeCarrySparks(jetSpawnCarry, deltaTime, 55.0f, 4)) {
            for (const auto &m : marmotSystem.getMarmots()) {
                if (m.active) {
                    marmotJetPool.emitBurstAt(marmotSystem.jetpackNozzlePosition(m),
                                              emitPerMarmot, ParticleStyle::JETPACK);
                }
            }
        }
        marmotJetPool.setCamera(view);
        marmotJetPool.update(deltaTime, false);

        if (int emitPerMeteor = takeCarrySparks(meteorTrailCarry, deltaTime, 70.0f, 4)) {
            for (const auto &m : meteorSystem.getMeteors()) {
                vec3 trailPos = m.position + vec3(0.0f, m.radius * 0.65f, 0.0f) -
                                normalize(m.velocity) * (m.radius * 0.55f);
                meteorTrailPool.emitBurstAt(trailPos, emitPerMeteor, ParticleStyle::METEOR_TRAIL);
            }
        }
        meteorTrailPool.setCamera(view);
        meteorTrailPool.update(deltaTime, false);

        burstPool.setCamera(view);
        burstPool.update(deltaTime, false);
    }

    void drawWorld(int, int height, const mat4 &projection, const mat4 &view, float deltaTime)
    {
        drawSky(projection, view);

        setFrame(prog, projection, view);
        drawRobots();
        drawLasers();
        for (const auto &ast : level.rocks) {
            mat4 model = translate(mat4(1.0f), ast.position) *
                         rotate(mat4(1.0f), radians(ast.yaw), vec3(0, 1, 0)) *
                         scale(mat4(1.0f), ast.scale);
            drawMesh(moonRock, model, ROCK);
        }
        for (const auto &m : meteorSystem.getMeteors()) {
            mat4 model = translate(mat4(1.0f), m.position) *
                         rotate(mat4(1.0f), m.spin, normalize(vec3(1.0f, 1.0f, 0.2f))) *
                         scale(mat4(1.0f), vec3(m.radius));
            drawMesh(moonRock, model, ROCK);
        }
        prog->unbind();

        setFrame(texProg, projection, view);
        glUniform1f(texProg->getUniform("uvTileSize"), 0.0f);
        glUniform3f(texProg->getUniform("uvBoxScale"), 1.0f, 1.0f, 1.0f);
        setMaterial(texProg, GROUND);
        mat4 groundModel = mat4(1.0f);
        glUniformMatrix4fv(texProg->getUniform("M"), 1, GL_FALSE, value_ptr(groundModel));
        groundTexture->bind(texProg->getUniform("Texture0"));
        terrain.draw();
        groundTexture->unbind();

        // Draw textured skyscrapers, factory parts, concrete plazas, asphalt streets, and pads.
        shared_ptr<Texture> boundBuildingTex;
        for (const auto &b : level.buildings) {
            const auto it = surfaceStyles.find(b.material);
            const BuildingStyle &style = it != surfaceStyles.end() ? it->second : surfaceStyles.at(PAD);
            if (style.texture != boundBuildingTex) {
                if (boundBuildingTex) boundBuildingTex->unbind();
                style.texture->bind(texProg->getUniform("Texture0"));
                boundBuildingTex = style.texture;
            }
            setMaterial(texProg, b.material);
            glUniform3fv(texProg->getUniform("uvBoxScale"), 1, value_ptr(b.scale));
            glUniform1f(texProg->getUniform("uvTileSize"), style.tileSize);
            mat4 bModel = translate(mat4(1.0f), b.position) * scale(mat4(1.0f), b.scale);
            glUniformMatrix4fv(texProg->getUniform("M"), 1, GL_FALSE, value_ptr(bModel));
            cube->draw(texProg);
        }
        if (boundBuildingTex) boundBuildingTex->unbind();
        glUniform1f(texProg->getUniform("uvTileSize"), 0.0f);
        glUniform3f(texProg->getUniform("uvBoxScale"), 1.0f, 1.0f, 1.0f);

        vec3 forward = carForward();
        vec3 right = normalize(cross(forward, worldUp));
        vec3 carPos = vehicle.getPosition();
        vec3 targetUp = worldUp;
        if (vehicle.isGrounded()) {
            float hFront = level.surfaceHeightAt(carPos + forward * 1.4f, terrain);
            float hBack = level.surfaceHeightAt(carPos - forward * 1.4f, terrain);
            float hRight = level.surfaceHeightAt(carPos + right * 0.75f, terrain);
            float hLeft = level.surfaceHeightAt(carPos - right * 0.75f, terrain);
            // Build a basis aligned to the ground normal using finite height samples around the car,
            // then smooth carVisualUp with an exponential lerp so slope transitions look smooth.
            vec3 tFwd = normalize(forward * 2.8f + vec3(0.0f, hFront - hBack, 0.0f));
            vec3 tRight = normalize(right * 1.5f + vec3(0.0f, hRight - hLeft, 0.0f));
            targetUp = normalize(mix(worldUp, normalize(cross(tRight, tFwd)), 0.75f));
        } else {
            targetUp = normalize(worldUp - forward * glm::clamp(vehicle.getVerticalVelocity() / 42.0f, -0.25f, 0.25f));
        }
        carVisualUp = normalize(mix(carVisualUp, targetUp, 1.0f - std::exp(-12.0f * deltaTime)));

        vec3 visForward = normalize(forward - carVisualUp * dot(forward, carVisualUp));
        vec3 visRight = normalize(cross(visForward, carVisualUp));
        mat4 carRot(1.0f);
        carRot[0] = vec4(visRight, 0.0f);
        carRot[1] = vec4(carVisualUp, 0.0f);
        carRot[2] = vec4(-visForward, 0.0f);

        mat4 carModel = translate(mat4(1.0f), carPos + vec3(0, vehicle.getGroundOffset(), 0)) * carRot;
        glUniformMatrix4fv(texProg->getUniform("M"), 1, GL_FALSE, value_ptr(carModel));
        carTexture->bind(texProg->getUniform("Texture0"));
        for (const auto &part : car) {
            setMaterial(texProg, part.material);
            float shade = part.material == PAINT && darkPaint ? 0.45f : 1.0f;
            glUniform3f(texProg->getUniform("MatAmb"), 0.22f * shade, 0.22f * shade, 0.22f * shade);
            glUniform3f(texProg->getUniform("MatDif"), 0.8f * shade, 0.8f * shade, 0.8f * shade);
            part.mesh->draw(texProg);
        }
        carTexture->unbind();

        auto jetpackMatrixFor = [](const mat4 &marmotBase) {
            return marmotBase * translate(mat4(1.0f), vec3(0.0f, 0.92f, -0.34f)) *
                   scale(mat4(1.0f), vec3(0.45f, 0.54f, 0.34f));
        };
        vector<mat4> jetpackMatrices;
        setMaterial(texProg, MARMOT);
        marmotTexture->bind(texProg->getUniform("Texture0"));
        for (const auto &m : marmotSystem.getMarmots()) {
            if (!m.active) continue;
            mat4 baseModel = translate(mat4(1.0f), m.position) *
                             rotate(mat4(1.0f), m.yaw, worldUp) *
                             scale(mat4(1.0f), vec3(m.scale)) *
                             rotate(mat4(1.0f), radians(10.0f), vec3(1.0f, 0.0f, 0.0f));
            mat4 model = baseModel * marmotTransform;
            glUniformMatrix4fv(texProg->getUniform("M"), 1, GL_FALSE, value_ptr(model));
            for (const auto &part : marmot) part->draw(texProg);
            jetpackMatrices.push_back(jetpackMatrixFor(baseModel));
        }
        for (int slot = 0; slot < static_cast<int>(roofMarmotIndices.size()); ++slot) {
            float yOffset = 1.32f + static_cast<float>(slot) * 1.02f;
            mat4 roofBase = carModel * translate(mat4(1.0f), vec3(0.0f, yOffset, 0.50f)) *
                            rotate(mat4(1.0f), radians(180.0f), worldUp) *
                            scale(mat4(1.0f), vec3(0.75f));
            mat4 roofModel = roofBase * marmotTransform;
            glUniformMatrix4fv(texProg->getUniform("M"), 1, GL_FALSE, value_ptr(roofModel));
            for (const auto &part : marmot) part->draw(texProg);
            jetpackMatrices.push_back(jetpackMatrixFor(roofBase));
        }
        marmotTexture->unbind();

        jetpackTexture->bind(texProg->getUniform("Texture0"));
        for (const mat4 &jModel : jetpackMatrices) {
            glUniformMatrix4fv(texProg->getUniform("M"), 1, GL_FALSE, value_ptr(jModel));
            for (const auto &part : jetpack) part->draw(texProg);
        }
        jetpackTexture->unbind();

        setMaterial(texProg, MARMOT);
        rocketTexture->bind(texProg->getUniform("Texture0"));
        for (const auto &r : level.rockets) {
            mat4 rModel = translate(mat4(1.0f), r.position) *
                          rotate(mat4(1.0f), radians(r.yaw), worldUp) *
                          scale(mat4(1.0f), r.scale);
            glUniformMatrix4fv(texProg->getUniform("M"), 1, GL_FALSE, value_ptr(rModel));
            for (const auto &part : rocket) part->draw(texProg);
        }
        rocketTexture->unbind();
        texProg->unbind();

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glEnable(GL_PROGRAM_POINT_SIZE);
        partProg->bind();
        glUniformMatrix4fv(partProg->getUniform("P"), 1, GL_FALSE, value_ptr(projection));
        glUniformMatrix4fv(partProg->getUniform("V"), 1, GL_FALSE, value_ptr(view));
        glUniform1f(partProg->getUniform("viewportHeight"), float(height));
        sparkTexture->bind(partProg->getUniform("alphaTexture"));
        sparks.drawMe(partProg);
        boostSparks.drawMe(partProg);
        jumpSparks.drawMe(partProg);
        marmotJetPool.drawMe(partProg);
        meteorTrailPool.drawMe(partProg);
        burstPool.drawMe(partProg);
        sparkTexture->unbind();
        partProg->unbind();
        glDisable(GL_PROGRAM_POINT_SIZE);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    void drawHudOverlay(int width, int height, const mat4 &projection, const mat4 &view)
    {
        int roofCount = static_cast<int>(roofMarmotIndices.size());
        int roamingRemaining = static_cast<int>(marmotSystem.activeCount());
        int totalMarmots = static_cast<int>(marmotSystem.totalCount());
        int boostNumber = vehicle.getBoost() <= 0.0f
            ? 0
            : std::max(1, static_cast<int>(std::round(vehicle.getBoost())));
        string scoreLine = "LEFT: " + to_string(roamingRemaining) +
                           " | SAVED: " + to_string(rescuedMarmots) + "/" + to_string(totalMarmots) +
                           " | ROOF: " + to_string(roofCount) + "/" + to_string(maxRoofMarmots) +
                           " | HP: " + to_string(health) +
                           " | BOOST: " + to_string(boostNumber);
        string timerLine = "MODE: " + string(difficultyLabel(difficulty)) +
                           " | TIME: " + formatTime(runTimer) +
                           " | BEST: " + (currentHasBest() ? formatTime(currentBestTime()) : "--") +
                           " | SEED: " + to_string(worldSeed) +
                           (devMode ? " | DEV: ON" : "");
        if (cameraLabMode) {
            scoreLine = "CAM LAB  |  N: CLIMBS  W: CRATER  E: MOGULS/ALLEY  S: VALLEY";
            char camStats[128];
            std::snprintf(camStats, sizeof(camStats),
                          "LIVE FOV: %.1f  |  AHEAD SLOPE: %.1f DEG  |  SPEED: %.1f",
                          chaseCamera.getFovDegrees(), chaseCamera.getLastSlopeDeg(), vehicle.getSpeed());
            timerLine = string(camStats);
        }
        string promptLine = hudBanner;
        vec4 promptColor = cameraLabMode
            ? vec4(0.45f, 1.0f, 0.75f, 1.0f)
            : (roofCount > 0 ? vec4(1.0f, 0.55f, 0.85f, 1.0f) : vec4(1.0f, 0.88f, 0.35f, 1.0f));
        bool finalTenTracker = !cameraLabMode && roamingRemaining > 0 &&
                               static_cast<size_t>(roamingRemaining) <= finalTenThreshold();
        if (promptLine.empty()) {
            if (cameraLabMode) {
                promptLine = "9: EXIT LAB  |  BRK/TAB: SELECT  |  -/+: TUNE  |  BKSP: RESET";
            } else if (roamingRemaining == 0 && roofCount == 0) {
                promptLine = newRecord
                    ? "ALL " + to_string(totalMarmots) + " SAVED! NEW RECORD: " + formatTime(runTimer) + "!"
                    : "ALL " + to_string(totalMarmots) + " SAVED IN " + formatTime(runTimer) + "!";
                promptColor = vec4(0.45f, 1.0f, 0.55f, 1.0f);
            } else if (roofCount >= maxRoofMarmots) {
                promptLine = "ROOF FULL (3/3)! RETURN TO THE ORANGE PAD (+15 HP)!";
            } else if (roofCount > 0) {
                promptLine = "ROOF: " + to_string(roofCount) + "/3! FIND MORE (" +
                             to_string(roamingRemaining) + " LEFT) OR GO TO PAD!";
            } else {
                promptLine = "CHASE THE FLYING MARMOTS! (" + to_string(roamingRemaining) + " LEFT)";
            }
        }

        hud.begin(width, height);
        if (damageFlashTimer > 0.0f) {
            float alpha = 0.34f * (damageFlashTimer / damageFlashDuration);
            hud.drawBox(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height),
                        vec4(0.95f, 0.08f, 0.05f, alpha));
        }
        if (!showStartOverlay && !cameraLabMode) {
            draw2dMarmotMarkers(width, height, projection, view, vehicle.getPosition(), finalTenTracker);
        }
        hud.drawBox(16.0f, 16.0f, 880.0f, 110.0f, vec4(0.03f, 0.04f, 0.08f, 0.72f));
        hud.drawText(28.0f, 26.0f, 2.0f, scoreLine, vec4(0.95f, 0.97f, 1.0f, 1.0f));
        hud.drawText(28.0f, 48.0f, 2.0f, timerLine, vec4(0.70f, 0.95f, 1.0f, 1.0f));
        hud.drawText(28.0f, 70.0f, 2.0f, promptLine, promptColor);
        string helpLine = devMode
            ? "DEV ON (F1)  9:CAM LAB  0:FINAL  F/B/G:CAM  C:NOCLIP  P:PAUSE  1-3:BOIDS  Q/E:LIGHT"
            : "WASD: DRIVE  SHIFT: BOOST  V: JUMP  MOUSE/ARROWS: CAM  R: RETRY  N: SEED  H: HELP";
        hud.drawText(28.0f, 96.0f, 1.45f, helpLine,
                     devMode ? vec4(1.0f, 0.78f, 0.35f, 1.0f) : vec4(0.70f, 0.76f, 0.85f, 1.0f));

        if (devMode && !showStartOverlay) {
            const ChaseCameraParams &cp = chaseCamera.getParams();
            float tunerW = 360.0f;
            float tunerH = 248.0f;
            float tunerX = std::max(906.0f, static_cast<float>(width) - tunerW - 16.0f);
            float tunerY = 16.0f;
            hud.drawBox(tunerX, tunerY, tunerW, tunerH, vec4(0.03f, 0.05f, 0.10f, 0.80f));
            char hdr[64];
            std::snprintf(hdr, sizeof(hdr), "CAM TUNER   FOV %.1f  SLOPE %.1f",
                          chaseCamera.getFovDegrees(), chaseCamera.getLastSlopeDeg());
            hud.drawText(tunerX + 14.0f, tunerY + 12.0f, 1.55f, hdr, vec4(0.45f, 1.0f, 0.75f, 1.0f));

            const char *labels[numCamParams] = {
                "DISTANCE", "PITCH DEG", "SLOPE FOLLOW", "LOOK AHEAD",
                "BASE FOV", "CLIMB +FOV", "AUTO CENTER"
            };
            const float floatVals[6] = {
                cp.distance, cp.pitchDeg, cp.slopeFollow,
                cp.lookAheadGain, cp.baseFovDeg, cp.climbFovBoostDeg
            };
            const char *fmts[6] = {"%.1f", "%.1f", "%.2f", "%.2f", "%.0f", "%.0f"};
            for (int r = 0; r < numCamParams; ++r) {
                float rowY = tunerY + 42.0f + static_cast<float>(r) * 24.0f;
                bool active = (r == selectedCamParam);
                if (active) {
                    hud.drawBox(tunerX + 10.0f, rowY - 3.0f, tunerW - 20.0f, 20.0f,
                                vec4(0.22f, 0.32f, 0.55f, 0.75f));
                }
                char valBuf[24];
                if (r < 6) {
                    std::snprintf(valBuf, sizeof(valBuf), fmts[r], floatVals[r]);
                } else {
                    std::snprintf(valBuf, sizeof(valBuf), "%s", cp.autoRecenter ? "ON" : "OFF");
                }
                char rowBuf[64];
                std::snprintf(rowBuf, sizeof(rowBuf), "%s %-13s: %s",
                              active ? "-" : " ", labels[r], valBuf);
                hud.drawText(tunerX + 16.0f, rowY, 1.5f, rowBuf,
                             active ? vec4(1.0f, 0.90f, 0.30f, 1.0f) : vec4(0.82f, 0.88f, 0.96f, 1.0f));
            }
            hud.drawText(tunerX + 14.0f, tunerY + 216.0f, 1.3f,
                         "9:LAB  TAB/BRK:ROW  -/+:TUNE  BKSP:RST",
                         vec4(0.68f, 0.78f, 0.88f, 1.0f));
        }

        if (showStartOverlay) {
            float boxW = 920.0f;
            float boxH = 442.0f;
            float boxX = std::max(16.0f, width * 0.5f - boxW * 0.5f);
            float boxY = std::max(140.0f, height * 0.5f - boxH * 0.5f + 24.0f);
            hud.drawBox(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height),
                        vec4(0.01f, 0.02f, 0.05f, 0.52f));
            hud.drawBox(boxX, boxY, boxW, boxH, vec4(0.03f, 0.05f, 0.11f, 0.92f));

            hud.drawText(boxX + 26.0f, boxY + 20.0f, 2.5f, "SAVE THE MARMOTS",
                         vec4(0.45f, 1.0f, 0.55f, 1.0f));
            hud.drawText(boxX + 26.0f, boxY + 56.0f, 1.7f,
                         "SAVE FLYING MARMOTS (MAX 3 ON ROOF) AND DELIVER THEM TO THE ORANGE PAD",
                         vec4(0.95f, 0.97f, 1.0f, 1.0f));
            hud.drawText(boxX + 26.0f, boxY + 84.0f, 1.7f,
                         "3/3 STACK: +15 HP  |  SMASH ROBOTS: +BOOST  |  DEATH: +1:00 PENALTY",
                         vec4(1.0f, 0.88f, 0.35f, 1.0f));

            bool isNormal = (difficulty == GameDifficulty::NORMAL);
            bool isHard = (difficulty == GameDifficulty::HARD);
            bool isVeryHard = (difficulty == GameDifficulty::VERY_HARD);
            hud.drawText(boxX + 26.0f, boxY + 128.0f, 1.9f,
                         string(isNormal ? "-> " : "   ") +
                         "1: NORMAL - 12 MARMOTS, FASTER METEOR RAMP + FINAL TRACK AT 9 LEFT",
                         isNormal ? vec4(0.45f, 1.0f, 0.55f, 1.0f) : vec4(0.68f, 0.74f, 0.82f, 1.0f));
            hud.drawText(boxX + 26.0f, boxY + 162.0f, 1.9f,
                         string(isHard ? "-> " : "   ") +
                         "2: HARD   - 19 MARMOTS, STEEPER HILLS, MORE ROCKS + MORE BOTS",
                         isHard ? vec4(1.0f, 0.58f, 0.25f, 1.0f) : vec4(0.68f, 0.74f, 0.82f, 1.0f));
            hud.drawText(boxX + 26.0f, boxY + 196.0f, 1.9f,
                         string(isVeryHard ? "-> " : "   ") +
                         "3: VERY HARD - 20 MARMOTS, GIANT HILLS + CRATERS, EXTRA LEADERS",
                         isVeryHard ? vec4(1.0f, 0.28f, 0.28f, 1.0f) : vec4(0.68f, 0.74f, 0.82f, 1.0f));

            hud.drawText(boxX + 26.0f, boxY + 248.0f, 1.6f,
                         "WASD: DRIVE   SHIFT: BOOST   SPACE: DRIFT   V: JUMP   T: CAR RESET",
                         vec4(0.78f, 0.90f, 1.0f, 1.0f));
            hud.drawText(boxX + 26.0f, boxY + 276.0f, 1.6f,
                         "MOUSE/ARROWS: MOVE CAMERA   RIGHT-CLICK: RESET CAMERA",
                         vec4(0.78f, 0.90f, 1.0f, 1.0f));
            hud.drawText(boxX + 26.0f, boxY + 304.0f, 1.6f,
                         "R: RETRY SEED   N: NEW SEED   U: MUTE MUSIC   H: CLOSE/OPEN HELP",
                         vec4(0.78f, 0.90f, 1.0f, 1.0f));
            hud.drawText(boxX + 26.0f, boxY + 338.0f, 1.5f,
                         devMode ? "F1: DEV ON (9:CAM LAB  0:FINAL  TAB/BRK:PARAM  -/+:TUNE  BKSP:RESET  F/B/G:CAM)"
                                 : "F1: DEV TOOLS TOGGLE (OFF FOR NORMAL PLAY)",
                         devMode ? vec4(1.0f, 0.75f, 0.35f, 1.0f) : vec4(0.60f, 0.66f, 0.75f, 1.0f));
            hud.drawText(boxX + 26.0f, boxY + 386.0f, 2.1f,
                         "PRESS ENTER OR SPACE TO PLAY   (1 / 2 / 3 SELECTS MODE)",
                         vec4(0.45f, 1.0f, 0.55f, 1.0f));
        } else if (runCompleted) {
            float boxW = 680.0f;
            float boxH = 138.0f;
            float boxX = std::max(16.0f, width * 0.5f - boxW * 0.5f);
            float boxY = std::max(140.0f, height * 0.34f);
            string modeTag = string(" (") + difficultyLabel(difficulty) + ")";
            string summaryTitle = newRecord
                ? "ALL " + to_string(totalMarmots) + " SAVED" + modeTag + "! NEW RECORD!"
                : "ALL " + to_string(totalMarmots) + " SAVED" + modeTag + "!";
            string summaryTime = "TIME: " + formatTime(runTimer) +
                                 "  |  BEST: " + formatTime(currentBestTime());
            string summaryStats = "ROBOTS SMASHED: " + to_string(robotsSmashed) +
                                  "  |  3/3 STACKS: " + to_string(fullDeliveries) +
                                  "  |  HITS: " + to_string(hitsTaken);
            string summaryHint = "SEED: " + to_string(worldSeed) +
                                 "  |  R: RETRY SEED  |  N: NEW SEED";
            hud.drawBox(boxX, boxY, boxW, boxH, vec4(0.03f, 0.05f, 0.10f, 0.86f));
            hud.drawText(boxX + 24.0f, boxY + 18.0f, 2.2f, summaryTitle, vec4(0.45f, 1.0f, 0.55f, 1.0f));
            hud.drawText(boxX + 24.0f, boxY + 48.0f, 2.0f, summaryTime, vec4(0.95f, 0.97f, 1.0f, 1.0f));
            hud.drawText(boxX + 24.0f, boxY + 74.0f, 2.0f, summaryStats, vec4(1.0f, 0.88f, 0.35f, 1.0f));
            hud.drawText(boxX + 24.0f, boxY + 104.0f, 1.8f, summaryHint, vec4(0.70f, 0.92f, 1.0f, 1.0f));
        }
        hud.end();
    }

    void render()
    {
        int width, height;
        glfwGetFramebufferSize(windowManager->getHandle(), &width, &height);
        if (width == 0 || height == 0) return;
        glViewport(0, 0, width, height);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        float currentFrameTime = static_cast<float>(glfwGetTime());
        float deltaTime = (lastFrameTime == 0.0f) ? 0.016f : (currentFrameTime - lastFrameTime);
        if (deltaTime > 0.1f) deltaTime = 0.1f;
        lastFrameTime = currentFrameTime;

        bool pausedInMenu = showStartOverlay;
        bool driving = !pausedInMenu && drivingMode && !boidOverview && !inTour;
        if (!driving) vehicle.stop();

        if (!pausedInMenu) {
            stepSimulation(deltaTime, driving);
        } else {
            musicSystem.update(deltaTime, runCompleted || isFinalTenActive());
        }
        bool throttleHeld = driving && (keys[GLFW_KEY_W] || keys[GLFW_KEY_S]);
        musicSystem.updateEngineSfx(deltaTime, vehicle.getSpeed(), throttleHeld,
                                    vehicle.isBoosting(), driving, vehicle.isDrifting());
        mat4 view = computeCameraView(deltaTime);
        float fovDeg = (drivingMode && !boidOverview && !inTour) ? chaseCamera.getFovDegrees() : 45.0f;
        mat4 projection = perspective(radians(fovDeg), width / float(height), 0.1f, 1500.0f);
        updateParticles(pausedInMenu ? 0.0f : deltaTime, view);
        drawWorld(width, height, projection, view, pausedInMenu ? 0.0f : deltaTime);
        drawHudOverlay(width, height, projection, view);
    }
};

int main(int argc, char *argv[])
{
    // Accept a resource path, or look in resources/ and ../resources/.
    string resources = "resources";
    if (argc > 1) {
        resources = argv[1];
    } else {
        ifstream test("resources/simple_vert.glsl");
        if (!test.good()) {
            ifstream testParent("../resources/simple_vert.glsl");
            if (testParent.good()) {
                resources = "../resources";
            }
        }
    }

    WindowManager windowManager;
    if (!windowManager.init(1280, 800)) return 1;

    int status = 0;
    {
        Application application;
        application.windowManager = &windowManager;
        windowManager.setEventCallbacks(&application);
        // Hide and capture the cursor so looking around continues past window edges.
        glfwSetInputMode(windowManager.getHandle(), GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        try {
            application.init(resources);
            application.initGeom(resources);
            while (!glfwWindowShouldClose(windowManager.getHandle())) {
                application.render();
                glfwSwapBuffers(windowManager.getHandle());
                glfwPollEvents();
            }
        } catch (const exception &error) {
            cerr << error.what() << endl;
            status = 1;
        }
    }
    windowManager.shutdown();
    return status;
}
