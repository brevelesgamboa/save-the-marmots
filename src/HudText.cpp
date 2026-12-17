#include "HudText.h"

#include <array>
#include <cctype>
#include <stdexcept>
#include <vector>
#include <glm/gtc/type_ptr.hpp>

#include "Program.h"

namespace
{
// 5x7 pixel font rows (each byte's low 5 bits represent columns left-to-right).
struct GlyphRows
{
    char ch;
    std::array<unsigned char, 7> rows;
};

const GlyphRows kGlyphs[] = {
    {' ', {{0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}}},
    {'!', {{0x04, 0x04, 0x04, 0x04, 0x00, 0x00, 0x04}}},
    {'(', {{0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}}},
    {')', {{0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}}},
    {'+', {{0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00}}},
    {',', {{0x00, 0x00, 0x00, 0x00, 0x00, 0x04, 0x08}}},
    {'-', {{0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}}},
    {'.', {{0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x04}}},
    {'/', {{0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10}}},
    {':', {{0x00, 0x04, 0x00, 0x00, 0x04, 0x00, 0x00}}},
    {'>', {{0x10, 0x08, 0x04, 0x02, 0x04, 0x08, 0x10}}},
    {'|', {{0x04, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}}},
    {'0', {{0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}}},
    {'1', {{0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}}},
    {'2', {{0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}}},
    {'3', {{0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}}},
    {'4', {{0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}}},
    {'5', {{0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}}},
    {'6', {{0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}}},
    {'7', {{0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}}},
    {'8', {{0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}}},
    {'9', {{0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}}},
    {'A', {{0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}}},
    {'B', {{0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}}},
    {'C', {{0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}}},
    {'D', {{0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}}},
    {'E', {{0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}}},
    {'F', {{0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}}},
    {'G', {{0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}}},
    {'H', {{0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}}},
    {'I', {{0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}}},
    {'J', {{0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}}},
    {'K', {{0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}}},
    {'L', {{0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}}},
    {'M', {{0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}}},
    {'N', {{0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}}},
    {'O', {{0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}}},
    {'P', {{0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}}},
    {'Q', {{0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}}},
    {'R', {{0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}}},
    {'S', {{0x0E, 0x11, 0x10, 0x0E, 0x01, 0x11, 0x0E}}},
    {'T', {{0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}}},
    {'U', {{0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}}},
    {'V', {{0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}}},
    {'W', {{0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}}},
    {'X', {{0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}}},
    {'Y', {{0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}}},
    {'Z', {{0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}}}
};

constexpr int kAtlasCols = 16;
constexpr int kAtlasRows = 6;
constexpr int kCellW = 8;
constexpr int kCellH = 8;
constexpr int kTexW = kAtlasCols * kCellW;
constexpr int kTexH = kAtlasRows * kCellH;
}

HudText::~HudText()
{
    releaseGPU();
}

void HudText::releaseGPU()
{
    if (vbo) glDeleteBuffers(1, &vbo);
    if (vao) glDeleteVertexArrays(1, &vao);
    if (fontTexture) glDeleteTextures(1, &fontTexture);
    vbo = vao = fontTexture = 0;
}

void HudText::init(const std::string &resources)
{
    releaseGPU();

    shader = std::make_shared<Program>();
    shader->setVerbose(true);
    shader->setShaderNames(resources + "/hud_vert.glsl", resources + "/hud_frag.glsl");
    if (!shader->init()) throw std::runtime_error("Could not initialize HUD shaders.");
    shader->addUniform("viewport");
    shader->addUniform("fontTex");
    shader->addUniform("uColor");
    shader->addUniform("useTexture");

    // Pack the 5x7 glyphs into a 128x48 single-channel font atlas.
    std::vector<unsigned char> pixels(static_cast<std::size_t>(kTexW) * kTexH, 0);
    for (const auto &glyph : kGlyphs) {
        int idx = static_cast<int>(glyph.ch) - 32;
        if (idx < 0 || idx >= kAtlasCols * kAtlasRows) continue;
        int col = idx % kAtlasCols;
        int row = idx / kAtlasCols;
        for (int gy = 0; gy < 7; ++gy) {
            unsigned char bits = glyph.rows[gy];
            for (int gx = 0; gx < 5; ++gx) {
                if ((bits >> (4 - gx)) & 1) {
                    int px = col * kCellW + gx + 1;
                    int py = row * kCellH + gy;
                    pixels[static_cast<std::size_t>(py) * kTexW + px] = 255;
                }
            }
        }
    }

    glGenTextures(1, &fontTexture);
    glBindTexture(GL_TEXTURE_2D, fontTexture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, kTexW, kTexH, 0, GL_RED, GL_UNSIGNED_BYTE, pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, 6 * 4 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          reinterpret_cast<const void *>(2 * sizeof(float)));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void HudText::begin(int width, int height)
{
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    shader->bind();
    glUniform2f(shader->getUniform("viewport"), static_cast<float>(width),
                static_cast<float>(height));
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, fontTexture);
    glUniform1i(shader->getUniform("fontTex"), 0);
    glBindVertexArray(vao);
}

void HudText::drawBox(float x, float y, float w, float h, const glm::vec4 &color) const
{
    glUniform1i(shader->getUniform("useTexture"), 0);
    glUniform4fv(shader->getUniform("uColor"), 1, glm::value_ptr(color));

    const float verts[] = {
        x,     y,     0.0f, 0.0f,
        x,     y + h, 0.0f, 0.0f,
        x + w, y + h, 0.0f, 0.0f,
        x,     y,     0.0f, 0.0f,
        x + w, y + h, 0.0f, 0.0f,
        x + w, y,     0.0f, 0.0f
    };
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

void HudText::drawText(float x, float y, float scale, const std::string &text,
                       const glm::vec4 &color) const
{
    glUniform1i(shader->getUniform("useTexture"), 1);
    glUniform4fv(shader->getUniform("uColor"), 1, glm::value_ptr(color));

    float charW = 6.0f * scale;
    float charH = 7.0f * scale;
    float advance = 6.5f * scale;
    float cursorX = x;

    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    for (unsigned char raw : text) {
        char ch = static_cast<char>(std::toupper(raw));
        int idx = static_cast<int>(ch) - 32;
        if (idx < 0 || idx >= kAtlasCols * kAtlasRows) idx = 0;

        int col = idx % kAtlasCols;
        int row = idx / kAtlasCols;
        float u0 = static_cast<float>(col * kCellW + 1) / static_cast<float>(kTexW);
        float v0 = static_cast<float>(row * kCellH) / static_cast<float>(kTexH);
        float u1 = static_cast<float>(col * kCellW + 6) / static_cast<float>(kTexW);
        float v1 = static_cast<float>(row * kCellH + 7) / static_cast<float>(kTexH);

        const float verts[] = {
            cursorX,         y,         u0, v0,
            cursorX,         y + charH, u0, v1,
            cursorX + charW, y + charH, u1, v1,
            cursorX,         y,         u0, v0,
            cursorX + charW, y + charH, u1, v1,
            cursorX + charW, y,         u1, v0
        };
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(verts), verts);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        cursorX += advance;
    }
}

void HudText::end() const
{
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    shader->unbind();
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}
