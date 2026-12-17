#include "Collision.h"

#include <limits>
#include <stdexcept>

namespace
{
bool triangleIntersectsBox(const glm::vec3 &a, const glm::vec3 &b, const glm::vec3 &c,
                           const OrientedBox &box)
{
    float cosine = std::cos(box.yaw), sine = std::sin(box.yaw);
    auto toLocal = [&](glm::vec3 point) {
        point -= box.center;
        return glm::vec3(cosine * point.x - sine * point.z, point.y,
                         sine * point.x + cosine * point.z);
    };
    glm::vec3 vertices[] = {toLocal(a), toLocal(b), toLocal(c)};
    glm::vec3 edges[] = {vertices[1] - vertices[0], vertices[2] - vertices[1],
                         vertices[0] - vertices[2]};
    const glm::vec3 axes[] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    auto separated = [&](const glm::vec3 &axis) {
        float p0 = glm::dot(vertices[0], axis);
        float p1 = glm::dot(vertices[1], axis);
        float p2 = glm::dot(vertices[2], axis);
        float radius = glm::dot(box.halfExtents, glm::abs(axis));
        return std::min(p0, std::min(p1, p2)) > radius ||
               std::max(p0, std::max(p1, p2)) < -radius;
    };
    // Check Y overlap first, then run 2D SAT on the 4 XZ side/forward axes (since triangles
    // vs box uses the full 13 axes below, whereas upright car/building boxes only rotate around Y).
    for (const auto &axis : axes) if (separated(axis)) return false;
    if (separated(glm::cross(edges[0], edges[1]))) return false;
    // Test triangle edges crossed with box axes so diagonal edges don't give false overlaps.
    for (const auto &edge : edges) {
        for (const auto &axis : axes) if (separated(glm::cross(edge, axis))) return false;
    }
    return true;
}

glm::vec3 closestOnTriangle(const glm::vec3 &point, const glm::vec3 &a,
                             const glm::vec3 &b, const glm::vec3 &c)
{
    glm::vec3 ab = b - a, ac = c - a, ap = point - a;
    float d1 = glm::dot(ab, ap), d2 = glm::dot(ac, ap);
    if (d1 <= 0 && d2 <= 0) return a;
    glm::vec3 bp = point - b;
    float d3 = glm::dot(ab, bp), d4 = glm::dot(ac, bp);
    if (d3 >= 0 && d4 <= d3) return b;
    float vc = d1 * d4 - d3 * d2;
    if (vc <= 0 && d1 >= 0 && d3 <= 0) return a + ab * (d1 / (d1 - d3));
    glm::vec3 cp = point - c;
    float d5 = glm::dot(ab, cp), d6 = glm::dot(ac, cp);
    if (d6 >= 0 && d5 <= d6) return c;
    float vb = d5 * d2 - d1 * d6;
    if (vb <= 0 && d2 >= 0 && d6 <= 0) return a + ac * (d2 / (d2 - d6));
    float va = d3 * d6 - d5 * d4;
    if (va <= 0 && d4 >= d3 && d5 >= d6) {
        return b + (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6)));
    }
    float inverse = 1.0f / (va + vb + vc);
    return a + ab * (vb * inverse) + ac * (vc * inverse);
}
}

MeshCollider::MeshCollider(const std::vector<glm::vec3> &localTriangles, const glm::mat4 &model)
    : bounds(glm::vec3(std::numeric_limits<float>::max()),
             glm::vec3(-std::numeric_limits<float>::max()))
{
    if (localTriangles.empty() || localTriangles.size() % 3 != 0) {
        throw std::invalid_argument("Rock collider requires complete triangles.");
    }
    triangles.reserve(localTriangles.size());
    for (const auto &vertex : localTriangles) {
        glm::vec3 point(model * glm::vec4(vertex, 1.0f));
        triangles.push_back(point);
        bounds.min = glm::min(bounds.min, point);
        bounds.max = glm::max(bounds.max, point);
    }
}

bool MeshCollider::containsPoint(const glm::vec3 &point) const
{
    if (!bounds.containsPoint(point)) return false;
    // Odd/even ray crossings detect a car or camera stuck inside a closed rock mesh.
    // Shoot an oblique ray so it avoids vertices, and merge nearly identical distances so shared triangle edges count once.
    const glm::vec3 direction = glm::normalize(glm::vec3(1.0f, 0.371f, 0.217f));
    std::vector<float> crossings;
    for (std::size_t i = 0; i < triangles.size(); i += 3) {
        // Moller-Trumbore ray vs triangle test.
        glm::vec3 edge1 = triangles[i + 1] - triangles[i];
        glm::vec3 edge2 = triangles[i + 2] - triangles[i];
        glm::vec3 p = glm::cross(direction, edge2);
        float determinant = glm::dot(edge1, p);
        if (std::abs(determinant) < 0.000001f) continue;
        float inverse = 1.0f / determinant;
        glm::vec3 fromVertex = point - triangles[i];
        float u = glm::dot(fromVertex, p) * inverse;
        if (u < 0.0f || u > 1.0f) continue;
        glm::vec3 q = glm::cross(fromVertex, edge1);
        float v = glm::dot(direction, q) * inverse;
        if (v < 0.0f || u + v > 1.0f) continue;
        float distance = glm::dot(edge2, q) * inverse;
        if (distance > 0.000001f) crossings.push_back(distance);
    }
    std::sort(crossings.begin(), crossings.end());
    int count = 0;
    float previous = -1.0f;
    for (float distance : crossings) {
        if (distance - previous > 0.0001f) ++count;
        previous = distance;
    }
    return count % 2 != 0;
}

bool MeshCollider::intersects(const OrientedBox &box) const
{
    if (!bounds.intersects(box.worldBounds())) return false;
    for (std::size_t i = 0; i < triangles.size(); i += 3) {
        if (triangleIntersectsBox(triangles[i], triangles[i + 1], triangles[i + 2], box)) return true;
    }
    return containsPoint(box.center);
}

bool MeshCollider::intersectsSphere(const glm::vec3 &center, float radius) const
{
    if (!bounds.containsPoint(center, radius)) return false;
    for (std::size_t i = 0; i < triangles.size(); i += 3) {
        glm::vec3 gap = center - closestOnTriangle(center, triangles[i], triangles[i + 1], triangles[i + 2]);
        if (glm::dot(gap, gap) <= radius * radius) return true;
    }
    return containsPoint(center);
}
