#pragma once

#include <memory>
#include <string>
#include <glad/glad.h>
#include <glm/glm.hpp>

class Program;

// Simple bitmap-font 2D overlay for placeholder HUD text.
class HudText
{
public:
    ~HudText();
    void init(const std::string &resources);

    void begin(int width, int height);
    void drawBox(float x, float y, float w, float h, const glm::vec4 &color) const;
    void drawText(float x, float y, float scale, const std::string &text,
                  const glm::vec4 &color) const;
    void end() const;

private:
    std::shared_ptr<Program> shader;
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint fontTexture = 0;

    void releaseGPU();
};
