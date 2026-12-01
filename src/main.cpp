/*
 * Based on the course starter by Z. Wood, S. Sueda, and I. Dunn.
 */

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <vector>
#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <tiny_obj_loader/tiny_obj_loader.h>

#include "Bezier.h"
#include "BoidSystem.h"
#include "Collision.h"
#include "GLSL.h"
#include "particleSys.h"
#include "Program.h"
#include "Shape.h"
#include "Spline.h"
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
    vector<shared_ptr<Shape>> marmot;
    mat4 marmotTransform;
    shared_ptr<Texture> groundTexture;
    shared_ptr<Texture> carTexture;
    shared_ptr<Texture> marmotTexture;
    shared_ptr<Texture> skyTexture;
    shared_ptr<Program> partProg;
    shared_ptr<Texture> sparkTexture;
    GLuint skyVAO;

    enum Material {
        PAINT, ROCK, PAD, GROUND, RUBBER, METAL, SUIT, MARMOT,
        BUILDING_DARK, BUILDING_BLUE, BUILDING_WHITE, TRACK, ROBOT, LEADER
    };
    struct CarPart {
        shared_ptr<Shape> mesh;
        Material material;
    };
    vector<CarPart> car;
    float carGroundOffset = 0.0f;
    vec3 carPosition = vec3(0.0f, 0.4f, 35.0f);
    float carYaw = 0.0f;
    bool drivingMode = true;
    bool carBoosting = false;
    AABB carLocalBounds; // Measured from all parts of the car model.

    struct BuildingInstance {
        vec3 position;
        vec3 scale;
        Material material;
    };
    vector<BuildingInstance> buildings;

    struct PropInstance {
        vec3 position;
        vec3 scale;
        float yaw;
    };
    vector<PropInstance> sceneMarmots;
    vector<PropInstance> asteroidField;
    vector<PropInstance> jumpPads;

    BoidSystem flock;
    bool boidsPaused = false;
    bool boidOverview = false;
    float robotAnimationTime = 0.0f;
    particleSys sparks{vec3(0.0f)};
    // Separate particles let the boost and robot sparks run together.
    particleSys boostSparks{vec3(0.0f)};

    GLuint groundVAO, groundPos, groundNor, groundTex, groundIndices;
    // Free-camera position and look angles.
    vec3 cameraPosition = vec3(0.0f, 5.0f, 55.0f);
    const vec3 worldUp = vec3(0.0f, 1.0f, 0.0f);
    float phi = radians(-8.0f);    // Pitch: look up/down
    float theta = radians(-90.0f); // Yaw: look North along -Z
    const float mouseSensitivity = radians(0.1f); // Turn 0.1 degree per mouse pixel.
    double lastMouseX = 0.0, lastMouseY = 0.0;
    bool firstMouse = true;
    bool darkPaint = false;
    vec3 lightPosition = vec3(-2.0f, 25.0f, 15.0f);

    // Held keys control movement; single presses toggle settings.
    bool keys[1024] = {false};
    float lastFrameTime = 0.0f;

    // camera tour (G key)
    bool inTour = false;
    vector<Spline> tourSplines;
    size_t currentTourSegment = 0;
    const vec3 tourLookAt = vec3(0.0f, 30.0f, -90.0f);

    void initTour()
    {
        tourSplines.clear();
        currentTourSegment = 0;
        // fly past crater to north building
        tourSplines.emplace_back(
            vec3(0.0f, 14.0f, 60.0f),
            vec3(100.0f, 40.0f, 20.0f),
            vec3(80.0f, 85.0f, -60.0f),
            vec3(0.0f, 90.0f, -130.0f),
            12.0f
        );
        // fly back over west building and rocks
        tourSplines.emplace_back(
            vec3(0.0f, 90.0f, -130.0f),
            vec3(-80.0f, 85.0f, -60.0f),
            vec3(-110.0f, 35.0f, 25.0f),
            vec3(0.0f, 14.0f, 60.0f),
            12.0f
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
            if (key == GLFW_KEY_W || key == GLFW_KEY_A || key == GLFW_KEY_S ||
                key == GLFW_KEY_D || key == GLFW_KEY_SPACE || key == GLFW_KEY_LEFT_CONTROL) {
                boidOverview = false;
                inTour = false;
            }
            switch (key) {
                case GLFW_KEY_ESCAPE:
                    glfwSetWindowShouldClose(window, GL_TRUE);
                    break;
                case GLFW_KEY_G:
                    boidOverview = false;
                    inTour = !inTour;
                    if (inTour) initTour();
                    break;
                case GLFW_KEY_C:
                    collisionEnabled = !collisionEnabled;
                    cout << "Collision detection: " << (collisionEnabled ? "ON" : "OFF") << endl;
                    break;
                case GLFW_KEY_M:
                    darkPaint = !darkPaint;
                    break;
                case GLFW_KEY_F:
                    drivingMode = !drivingMode;
                    boidOverview = false;
                    inTour = false;
                    firstMouse = true;
                    if (!drivingMode) {
                        theta = radians(-90.0f) - carYaw;
                        phi = radians(-18.0f);
                    }
                    cout << "Camera: " << (drivingMode ? "driving" : "free camera") << endl;
                    break;
                case GLFW_KEY_T:
                    carPosition = vec3(0.0f, 0.4f, 35.0f);
                    carYaw = 0.0f;
                    cout << "Car reset." << endl;
                    break;
                case GLFW_KEY_B:
                    boidOverview = !boidOverview;
                    inTour = false;
                    cout << "Camera: " << (boidOverview ? "overview" : "previous view") << endl;
                    break;
                case GLFW_KEY_K:
                    // K is the manual robot-spark demo.
                    sparks.setSource(sparkSource());
                    sparks.reSet();
                    cout << "Spark burst (hold K for continuous emission)." << endl;
                    break;
                case GLFW_KEY_P:
                    boidsPaused = !boidsPaused;
                    cout << "Robots: " << (boidsPaused ? "paused" : "running") << endl;
                    break;
                case GLFW_KEY_R:
                    flock.reset();
                    robotAnimationTime = 0.0f;
                    cout << "Robot flock reset." << endl;
                    break;
                case GLFW_KEY_1:
                    // 1/2/3 let each flocking force be shown separately.
                    flock.separationEnabled = !flock.separationEnabled;
                    cout << "Separation: " << (flock.separationEnabled ? "ON" : "OFF") << endl;
                    break;
                case GLFW_KEY_2:
                    flock.alignmentEnabled = !flock.alignmentEnabled;
                    cout << "Alignment: " << (flock.alignmentEnabled ? "ON" : "OFF") << endl;
                    break;
                case GLFW_KEY_3:
                    flock.leaderFollowingEnabled = !flock.leaderFollowingEnabled;
                    cout << "Leader following: " << (flock.leaderFollowingEnabled ? "ON" : "OFF") << endl;
                    break;
            }
        }
    }

    void mouseCallback(GLFWwindow *, int, int, int) override {}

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

        if (boidOverview || drivingMode || inTour) return;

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
            shader->addAttribute("vertTex");
        }
        return shader;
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

        groundTexture = make_shared<Texture>();
        groundTexture->setFilename(resources + "/moonDust.png");
        groundTexture->init();
        groundTexture->setUnit(0);
        groundTexture->setWrapModes(GL_REPEAT, GL_REPEAT);

        carTexture = make_shared<Texture>();
        carTexture->setFilename(resources + "/Car_Texture.png");
        carTexture->init();
        carTexture->setUnit(0);
        carTexture->setWrapModes(GL_REPEAT, GL_REPEAT);

        marmotTexture = make_shared<Texture>();
        marmotTexture->setFilename(resources + "/marmot_texture.png");
        marmotTexture->init();
        marmotTexture->setUnit(0);
        marmotTexture->setWrapModes(GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE);

        skyProg = make_shared<Program>();
        skyProg->setShaderNames(resources + "/sky_vert.glsl", resources + "/sky_frag.glsl");
        if (!skyProg->init()) throw runtime_error("Could not initialize sky shaders.");
        skyProg->addUniform("inversePV");
        skyProg->addUniform("Texture0");
        glGenVertexArrays(1, &skyVAO);

        skyTexture = make_shared<Texture>();
        skyTexture->setFilename(resources + "/Blue Nebula 6 - 1024x1024.png");
        skyTexture->init();
        skyTexture->setUnit(0);
        skyTexture->setWrapModes(GL_REPEAT, GL_REPEAT);

        partProg = make_shared<Program>();
        partProg->setShaderNames(resources + "/spark_vert.glsl", resources + "/spark_frag.glsl");
        if (!partProg->init()) throw runtime_error("Could not initialize spark shaders.");
        for (const char *name : {"P", "V", "viewportHeight", "alphaTexture"}) partProg->addUniform(name);
        sparkTexture = make_shared<Texture>();
        sparkTexture->setFilename(resources + "/alpha.bmp");
        sparkTexture->init();
        sparkTexture->setUnit(0);
        sparkTexture->setWrapModes(GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE);
        sparks.gpuSetup();
        boostSparks.gpuSetup();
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
        carGroundOffset = -carLocalBounds.min.y;
        // Marmot export is Y-up; display it at 1.8 units tall.
        marmotTransform = loadProp(resources, "marmot.obj", marmot, 1.8f, false);

        // Clear any previous scene instances
        buildings.clear();
        jumpPads.clear();
        sceneMarmots.clear();
        asteroidField.clear();
        collision.staticColliders.clear();

        auto addBuilding = [&](vec3 center, vec3 size, Material mat) {
            buildings.push_back({center, size, mat});
            collision.addBox(center - size * 0.5f, center + size * 0.5f);
        };

        auto addTier = [&](float x, float z, float base_y, float width, float height, float depth, Material mat) -> float {
            vec3 size(width, height, depth);
            vec3 center(x, base_y + height * 0.5f, z);
            addBuilding(center, size, mat);
            return base_y + height;
        };

        auto addRock = [&](vec3 pos, vec3 sc, float yaw) {
            asteroidField.push_back({pos, sc, yaw});
            collision.addBox(pos - sc * 1.0f, pos + sc * 1.0f);
        };

        // landing pad and car spawn
        addBuilding(vec3(0.0f, 0.2f, 35.0f), vec3(14.0f, 0.4f, 18.0f), PAD);
        sceneMarmots.push_back({vec3(8.0f, 0.0f, 38.0f), vec3(1.2f), -45.0f});

        // buildings (tall base with blue rooftop)
        auto addBuildingWithRoof = [&](float x, float z, float baseW, float baseD, float baseH, float roofW, float roofD, float roofH, Material baseMat, Material roofMat) {
            float baseRoof = addTier(x, z, 0.0f, baseW, baseH, baseD, baseMat);
            addTier(x, z, baseRoof, roofW, roofH, roofD, roofMat);
            // Pad marker near the building.
            jumpPads.push_back({vec3(x > 0 ? x - baseW * 0.55f : x + baseW * 0.55f, 0.2f, z + 15.0f), vec3(7.0f, 0.4f, 7.0f), 0.0f});
        };

        // West building.
        addBuildingWithRoof(-80.0f, -90.0f, 55.0f, 85.0f, 55.0f, 38.0f, 62.0f, 8.0f, BUILDING_WHITE, BUILDING_BLUE);

        // East building.
        addBuildingWithRoof(80.0f, -90.0f, 55.0f, 85.0f, 55.0f, 38.0f, 62.0f, 8.0f, BUILDING_WHITE, BUILDING_BLUE);

        // North building.
        addBuildingWithRoof(0.0f, -165.0f, 60.0f, 95.0f, 55.0f, 44.0f, 72.0f, 8.0f, BUILDING_WHITE, BUILDING_BLUE);

        // Pad marker; bounce behavior is not implemented yet.
        jumpPads.push_back({vec3(0.0f, 0.2f, -85.0f), vec3(7.0f, 0.4f, 7.0f), 0.0f});

        // crater
        addBuilding(vec3(105.0f, 0, 15.0f), vec3(36.0f, 0.15f, 36.0f), ROCK);
        addRock(vec3(105.0f, 2.0f, 15.0f), vec3(7.0f, 4.5f, 6.0f), 15.0f);
        for (int i = 0; i < 16; ++i) {
            float angle = i * (2.0f * 3.14159265f / 16.0f);
            vec3 pos = vec3(105.0f + 25.0f * cos(angle), 1.0f, 15.0f + 25.0f * sin(angle));
            vec3 sc = vec3(3.5f, 2.2f, 3.2f);
            addRock(pos, sc, angle * 57.2958f);
        }

        // rocks
        addRock(vec3(-55.0f, 1.2f, -5.0f), vec3(2.8f, 2.0f, 2.5f), 25.0f);
        addRock(vec3(-75.0f, 1.5f, -18.0f), vec3(3.6f, 2.8f, 3.2f), -40.0f);
        addRock(vec3(-100.0f, 1.0f, -6.0f), vec3(2.4f, 1.8f, 2.2f), 65.0f);
        addRock(vec3(-65.0f, 1.8f, 22.0f), vec3(4.2f, 3.0f, 3.8f), 110.0f);
        addRock(vec3(-90.0f, 1.1f, 32.0f), vec3(2.8f, 2.0f, 2.6f), -85.0f);
        addRock(vec3(-120.0f, 2.5f, 12.0f), vec3(5.5f, 4.2f, 4.8f), 15.0f);
        addRock(vec3(-140.0f, 1.8f, -15.0f), vec3(4.0f, 2.8f, 3.4f), 50.0f);
        addRock(vec3(-130.0f, 2.0f, 38.0f), vec3(4.5f, 3.2f, 4.0f), -15.0f);

        initBoidYard();
        initGround();
    }

    void initBoidYard()
    {
        // Robots use sphere collisions; the car and camera use static boxes.
        auto block = [&](vec3 position, vec3 size, Material material, bool solid) {
            buildings.push_back({position, size, material});
            if (solid) collision.addBox(position - size * 0.5f, position + size * 0.5f);
        };
        // Yard floor and border strips.
        block(vec3(0, 0.02f, -5), vec3(76, 0.04f, 62), TRACK, false);
        block(vec3(-37.5f, 0.07f, -5), vec3(0.3f, 0.06f, 62), PAD, false);
        block(vec3(37.5f, 0.07f, -5), vec3(0.3f, 0.06f, 62), PAD, false);
        block(vec3(0, 0.07f, -35.5f), vec3(75, 0.06f, 0.3f), PAD, false);
        block(vec3(0, 0.07f, 25.5f), vec3(75, 0.06f, 0.3f), PAD, false);

        // Factory shed, door, and chimneys.
        block(vec3(0, 5, -44), vec3(30, 10, 12), BUILDING_DARK, true);
        block(vec3(0, 10.4f, -44), vec3(32, 0.8f, 14), BUILDING_BLUE, true);
        block(vec3(0, 3, -37.8f), vec3(10, 6, 0.2f), RUBBER, false);
        block(vec3(-10, 14, -46), vec3(3, 8, 3), METAL, true);
        block(vec3(10, 14, -46), vec3(3, 8, 3), METAL, true);

        vector<BoidObstacle> obstacles;
        for (vec3 position : {vec3(-18, 3, -16), vec3(18, 3, -16),
                              vec3(-18, 3, 8), vec3(18, 3, 8)}) {
            vec3 size(3.6f, 3.0f, 3.4f);
            asteroidField.push_back({position, size, 0.0f});
            vec3 minimum = position + moonRock->min * size;
            vec3 maximum = position + moonRock->max * size;
            collision.addBox(minimum, maximum);
            // Half the box diagonal gives a sphere that encloses the rock.
            obstacles.push_back({0.5f * (minimum + maximum),
                                 length(0.5f * (maximum - minimum))});
        }
        flock.setObstacles(obstacles);
        flock.reset();
    }

    void initGround()
    {
        // ground plane (-200 to +200)
        const float positions[] = {-200, 0, -200, -200, 0, 200, 200, 0, 200, 200, 0, -200};
        const float normals[] = {0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0};
        const float texcoords[] = {0, 0, 0, 100, 100, 100, 100, 0};
        const unsigned short indices[] = {0, 1, 2, 0, 2, 3};
        glGenVertexArrays(1, &groundVAO);
        glBindVertexArray(groundVAO);

        glGenBuffers(1, &groundPos);
        glBindBuffer(GL_ARRAY_BUFFER, groundPos);
        glBufferData(GL_ARRAY_BUFFER, sizeof(positions), positions, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);

        glGenBuffers(1, &groundNor);
        glBindBuffer(GL_ARRAY_BUFFER, groundNor);
        glBufferData(GL_ARRAY_BUFFER, sizeof(normals), normals, GL_STATIC_DRAW);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, nullptr);

        glGenBuffers(1, &groundTex);
        glBindBuffer(GL_ARRAY_BUFFER, groundTex);
        glBufferData(GL_ARRAY_BUFFER, sizeof(texcoords), texcoords, GL_STATIC_DRAW);
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 0, nullptr);

        glGenBuffers(1, &groundIndices);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, groundIndices);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);
        glBindVertexArray(0);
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
            case PAD: // Orange painted landing pad.
                ambient = vec3(0.13f, 0.065f, 0.018f); diffuse = vec3(0.9f, 0.36f, 0.06f);
                specular = vec3(0.35f, 0.27f, 0.16f); shine = 24.0f;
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
                ambient = vec3(0.04f, 0.05f, 0.07f); diffuse = vec3(0.18f, 0.22f, 0.28f);
                specular = vec3(0.5f, 0.55f, 0.6f); shine = 48.0f;
                break;
            case BUILDING_BLUE: 
                ambient = vec3(0.03f, 0.08f, 0.10f); diffuse = vec3(0.15f, 0.45f, 0.55f);
                specular = vec3(0.8f, 0.9f, 0.95f); shine = 64.0f;
                break;
            case BUILDING_WHITE: 
                ambient = vec3(0.12f, 0.13f, 0.15f); diffuse = vec3(0.65f, 0.68f, 0.72f);
                specular = vec3(0.6f, 0.6f, 0.65f); shine = 32.0f;
                break;
            case TRACK:
                ambient = vec3(0.055f, 0.065f, 0.08f); diffuse = vec3(0.20f, 0.23f, 0.28f);
                specular = vec3(0.03f); shine = 4.0f;
                break;
            case ROBOT:
                ambient = vec3(0.025f, 0.22f, 0.22f); diffuse = vec3(0.08f, 0.85f, 0.75f);
                specular = vec3(0.65f); shine = 32.0f;
                break;
            case LEADER:
                ambient = vec3(0.30f, 0.16f, 0.015f); diffuse = vec3(1.0f, 0.65f, 0.04f);
                specular = vec3(0.8f); shine = 48.0f;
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
        const auto &robots = flock.getBoids();
        for (size_t i = 0; i < robots.size(); ++i) {
            const auto &robot = robots[i];
            float heading = atan2(robot.velocity.x, robot.velocity.z);
            mat4 root = translate(mat4(1.0f), robot.position - vec3(0, 1.1f, 0)) *
                        rotate(mat4(1.0f), heading, worldUp);
            Material material = i == 0 ? LEADER : ROBOT;
            auto part = [&](vec3 center, vec3 size, Material surface) {
                drawMesh(cube, translate(root, center) * scale(mat4(1.0f), size), surface);
            };
            part(vec3(0, 1.15f, 0), vec3(0.9f, 1.0f, 0.55f), material);
            part(vec3(0, 1.9f, 0), vec3(0.7f, 0.6f, 0.6f), material);
            part(vec3(0, 1.95f, 0.31f), vec3(0.5f, 0.16f, 0.04f), RUBBER);
            // Offset the walking cycle so the robots do not all step together.
            float gait = 0.35f * sin(robotAnimationTime * 6.0f + float(i) * 0.7f);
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
        // The car model faces -Z at zero yaw.
        return vec3(-sin(carYaw), 0.0f, -cos(carYaw));
    }

    vec3 sparkSource() const
    {
        if (flock.getBoids().empty()) return vec3(0.0f);
        const auto &leader = flock.getBoids().front();
        vec3 forward = normalize(leader.velocity);
        vec3 side(forward.z, 0.0f, -forward.x);
        // Place the source at the leader's shoulder, rotated with its heading.
        return leader.position + side * 0.65f + vec3(0, 0.55f, 0);
    }

    float carSurfaceHeight(const vec3 &position) const
    {
        float height = 0.0f;
        auto includeSurface = [&](const vec3 &center, const vec3 &size) {
            if (abs(position.x - center.x) <= size.x * 0.5f &&
                abs(position.z - center.z) <= size.z * 0.5f) {
                height = std::max(height, center.y + size.y * 0.5f);
            }
        };
        // Low pads and the yard floor are drivable surfaces.
        for (const auto &b : buildings) {
            if (b.scale.y <= 0.5f) includeSurface(b.position, b.scale);
        }
        for (const auto &pad : jumpPads) includeSurface(pad.position, pad.scale);
        return height;
    }

    bool carIsBlocked(const vec3 &position, float yaw) const
    {
        // Rotate the car's measured box with its heading.
        vec3 localCenter = 0.5f * (carLocalBounds.min + carLocalBounds.max);
        vec3 half = 0.5f * (carLocalBounds.max - carLocalBounds.min);
        float c = cos(yaw), s = sin(yaw);
        vec3 center = position + vec3(c * localCenter.x + s * localCenter.z,
                                      carGroundOffset + localCenter.y,
                                      -s * localCenter.x + c * localCenter.z);
        vec3 extent(abs(c) * half.x + abs(s) * half.z, half.y,
                    abs(s) * half.x + abs(c) * half.z);
        AABB bounds(center - extent, center + extent);
        if (bounds.min.x < collision.worldBoundsMin.x ||
            bounds.max.x > collision.worldBoundsMax.x ||
            bounds.min.z < collision.worldBoundsMin.y ||
            bounds.max.z > collision.worldBoundsMax.y) return true;
        for (const auto &box : collision.staticColliders) {
            if (box.max.y <= 0.5f || !bounds.intersects(box)) continue;
            // Also check the car's side/forward axes. This rejects overlaps
            // that only touch an empty corner of the outer world-space box.
            vec3 delta = 0.5f * (box.min + box.max) - center;
            vec3 boxHalf = 0.5f * (box.max - box.min);
            if (abs(c * delta.x - s * delta.z) >
                half.x + abs(c) * boxHalf.x + abs(s) * boxHalf.z) continue;
            if (abs(s * delta.x + c * delta.z) >
                half.z + abs(s) * boxHalf.x + abs(c) * boxHalf.z) continue;
            return true;
        }
        return false;
    }

    void updateCar(float deltaTime)
    {
        carBoosting = false;
        float throttle = float(keys[GLFW_KEY_W]) - float(keys[GLFW_KEY_S]);
        if (throttle == 0.0f || deltaTime <= 0.0f) return;
        float steering = float(keys[GLFW_KEY_A]) - float(keys[GLFW_KEY_D]);
        float speed = throttle > 0.0f ? 16.0f : 8.0f;
        // Either Shift key doubles driving speed.
        bool boostHeld = keys[GLFW_KEY_LEFT_SHIFT] || keys[GLFW_KEY_RIGHT_SHIFT];
        if (boostHeld) speed *= 2.0f;
        // Small steps keep the boosted car from skipping thin obstacles.
        float remaining = std::min(deltaTime, 0.1f);
        while (remaining > 0.000001f) {
            float h = std::min(remaining, 1.0f / 120.0f);
            float nextYaw = carYaw + steering * radians(90.0f) * throttle * h;
            vec3 forward(-sin(nextYaw), 0.0f, -cos(nextYaw));
            vec3 next = carPosition + forward * throttle * speed * h;
            next.y = carSurfaceHeight(next);
            if (!collisionEnabled || !carIsBlocked(next, nextYaw)) {
                carPosition = next;
                carYaw = nextYaw;
                // Emit boost sparks only when the car actually moves.
                carBoosting = boostHeld;
            }
            remaining -= h;
        }
    }

    void render()
    {
        int width, height;
        glfwGetFramebufferSize(windowManager->getHandle(), &width, &height);
        if (width == 0 || height == 0) return;
        glViewport(0, 0, width, height);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Frame-rate independent delta time
        float currentFrameTime = static_cast<float>(glfwGetTime());
        float deltaTime = (lastFrameTime == 0.0f) ? 0.016f : (currentFrameTime - lastFrameTime);
        if (deltaTime > 0.1f) deltaTime = 0.1f;
        lastFrameTime = currentFrameTime;

        if (!boidsPaused) {
            flock.update(deltaTime);
            robotAnimationTime += deltaTime;
        }
        if (drivingMode && !boidOverview && !inTour) updateCar(deltaTime);
        else carBoosting = false;

        // Interactive light movement (Q/E)
        if (keys[GLFW_KEY_Q]) lightPosition.x -= 10.0f * deltaTime;
        if (keys[GLFW_KEY_E]) lightPosition.x += 10.0f * deltaTime;

        // Far plane covers the 400x400 scene.
        mat4 projection = perspective(radians(45.0f), width / float(height), 0.1f, 550.0f);
        mat4 view;

        if (boidOverview) {
            view = lookAt(vec3(0, 58, 76), vec3(0, 0, -6), worldUp);
        } else if (inTour && !tourSplines.empty()) {
            tourSplines[currentTourSegment].update(deltaTime);
            cameraPosition = tourSplines[currentTourSegment].getPosition();
            view = lookAt(cameraPosition, tourLookAt, worldUp);

            if (tourSplines[currentTourSegment].isDone()) {
                currentTourSegment++;
                if (currentTourSegment >= tourSplines.size()) {
                    initTour(); // Smoothly loop tour back to beginning
                }
            }

            // Movement keys cancel the camera tour.
            if (keys[GLFW_KEY_W] || keys[GLFW_KEY_S] || keys[GLFW_KEY_A] || keys[GLFW_KEY_D] ||
                keys[GLFW_KEY_SPACE] || keys[GLFW_KEY_LEFT_SHIFT]) {
                inTour = false;
            }
        } else if (drivingMode) {
            vec3 forward = carForward();
            cameraPosition = carPosition - forward * 10.0f + vec3(0, 5, 0);
            view = lookAt(cameraPosition, carPosition + forward * 3.0f + vec3(0, 1, 0), worldUp);
        } else {
            // Convert yaw and pitch to the free-camera look direction.
            vec3 cameraDirection;
            cameraDirection.x = cos(theta) * cos(phi);
            cameraDirection.y = sin(phi);
            cameraDirection.z = sin(theta) * cos(phi);
            cameraDirection = normalize(cameraDirection);

            vec3 forwardVec = cameraDirection;
            vec3 rightVec = normalize(cross(forwardVec, worldUp));

            float moveSpeed = 16.0f;
            if (keys[GLFW_KEY_LEFT_SHIFT]) moveSpeed = 32.0f; // Fast sprint

            vec3 moveDelta(0.0f);
            if (keys[GLFW_KEY_W]) moveDelta += forwardVec;
            if (keys[GLFW_KEY_S]) moveDelta -= forwardVec;
            if (keys[GLFW_KEY_D]) moveDelta += rightVec;
            if (keys[GLFW_KEY_A]) moveDelta -= rightVec;
            if (keys[GLFW_KEY_SPACE]) moveDelta += worldUp;
            if (keys[GLFW_KEY_LEFT_CONTROL]) moveDelta -= worldUp;

            if (length(moveDelta) > 0.0001f) {
                moveDelta = normalize(moveDelta) * (moveSpeed * deltaTime);
                vec3 desiredPos = cameraPosition + moveDelta;
                if (collisionEnabled) {
                    cameraPosition = collision.resolveMovement(cameraPosition, desiredPos, 0.6f);
                } else {
                    cameraPosition = desiredPos;
                }
            }

            vec3 lookAtPoint = cameraPosition + cameraDirection;
            view = lookAt(cameraPosition, lookAtPoint, worldUp);
        }

        // Update particles with the current camera even when robots are paused.
        sparks.setSource(sparkSource());
        sparks.setCamera(view);
        sparks.update(deltaTime, keys[GLFW_KEY_K]);
        // Reuse the spark effect at the rear of the car during boost.
        boostSparks.setSource(carPosition - carForward() * (carLocalBounds.max.z + 0.1f)
                             + vec3(0, 0.4f, 0));
        boostSparks.setCamera(view);
        boostSparks.update(deltaTime, carBoosting);

        drawSky(projection, view);
        setFrame(prog, projection, view);

        // draw buildings
        for (const auto &b : buildings) {
            mat4 model = translate(mat4(1.0f), b.position) * scale(mat4(1.0f), b.scale);
            drawMesh(cube, model, b.material);
        }

        // draw jump pads
        for (const auto &pad : jumpPads) {
            mat4 model = translate(mat4(1.0f), pad.position) * scale(mat4(1.0f), pad.scale);
            drawMesh(cube, model, PAD);
        }

        drawRobots();

        // draw rocks and crater
        for (const auto &ast : asteroidField) {
            mat4 model = translate(mat4(1.0f), ast.position) *
                         rotate(mat4(1.0f), radians(ast.yaw), vec3(0, 1, 0)) *
                         scale(mat4(1.0f), ast.scale);
            drawMesh(moonRock, model, ROCK);
        }

        prog->unbind();

        // draw ground
        setFrame(texProg, projection, view);
        setMaterial(texProg, GROUND);
        mat4 groundModel = mat4(1.0f);
        glUniformMatrix4fv(texProg->getUniform("M"), 1, GL_FALSE, value_ptr(groundModel));
        groundTexture->bind(texProg->getUniform("Texture0"));
        glBindVertexArray(groundVAO);
        glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, nullptr);
        glBindVertexArray(0);
        groundTexture->unbind();

        mat4 carModel = translate(mat4(1.0f), carPosition + vec3(0, carGroundOffset, 0)) *
                        rotate(mat4(1.0f), carYaw, worldUp);
        glUniformMatrix4fv(texProg->getUniform("M"), 1, GL_FALSE, value_ptr(carModel));
        carTexture->bind(texProg->getUniform("Texture0"));
        for (const auto &part : car) {
            setMaterial(texProg, part.material);
            // Texture supplies the color; M only changes the paint brightness.
            float shade = part.material == PAINT && darkPaint ? 0.45f : 1.0f;
            glUniform3f(texProg->getUniform("MatAmb"), 0.22f * shade, 0.22f * shade, 0.22f * shade);
            glUniform3f(texProg->getUniform("MatDif"), 0.8f * shade, 0.8f * shade, 0.8f * shade);
            part.mesh->draw(texProg);
        }
        carTexture->unbind();

        // Marmot uses the same texture shader as the car and ground.
        setMaterial(texProg, MARMOT);
        marmotTexture->bind(texProg->getUniform("Texture0"));
        for (const auto &m : sceneMarmots) {
            mat4 model = translate(mat4(1.0f), m.position) *
                         rotate(mat4(1.0f), radians(m.yaw), worldUp) *
                         scale(mat4(1.0f), m.scale) * marmotTransform;
            glUniformMatrix4fv(texProg->getUniform("M"), 1, GL_FALSE, value_ptr(model));
            for (const auto &part : marmot) part->draw(texProg);
        }
        marmotTexture->unbind();
        texProg->unbind();

        // Draw sparks last. Test against scene depth, but do not write depth
        // where the particle texture is transparent.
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
        sparkTexture->unbind();
        partProg->unbind();
        glDisable(GL_PROGRAM_POINT_SIZE);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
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
