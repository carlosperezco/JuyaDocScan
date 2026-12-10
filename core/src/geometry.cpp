/**
 * @file geometry.cpp
 * @brief Implementación de las utilidades de Quad.
 */
#include "juyadocscancore/geometry.h"

#include <algorithm>
#include <cmath>

namespace juyadocscan {

namespace {
/// Producto vectorial (z) de (b - a) × (c - b).
float cross(const Point2& a, const Point2& b, const Point2& c)
{
    return (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x);
}
} // namespace

bool Quad::isValid() const
{
    // Convexo: todos los giros con el mismo signo. Área mínima: 0,1 % de la imagen.
    float area = 0.0f;
    int positive = 0;
    int negative = 0;
    for (int i = 0; i < 4; ++i) {
        const Point2& a = p[static_cast<std::size_t>(i)];
        const Point2& b = p[static_cast<std::size_t>((i + 1) % 4)];
        const Point2& c = p[static_cast<std::size_t>((i + 2) % 4)];
        const float z = cross(a, b, c);
        if (z > 0.0f) ++positive;
        else if (z < 0.0f) ++negative;
        area += a.x * b.y - b.x * a.y;
    }
    if (!(positive == 4 || negative == 4)) return false;
    return std::fabs(area) * 0.5f > 0.001f;
}

void Quad::clamp()
{
    for (auto& q : p) {
        q.x = std::min(1.0f, std::max(0.0f, q.x));
        q.y = std::min(1.0f, std::max(0.0f, q.y));
    }
}

void Quad::sortCorners()
{
    // Ordena por ángulo alrededor del centro (sentido horario en coordenadas de imagen)
    // y después rota la lista para que empiece en la esquina más cercana a (0, 0).
    Point2 c;
    for (const auto& q : p) { c.x += q.x * 0.25f; c.y += q.y * 0.25f; }
    std::sort(p.begin(), p.end(), [&c](const Point2& a, const Point2& b) {
        return std::atan2(a.y - c.y, a.x - c.x) < std::atan2(b.y - c.y, b.x - c.x);
    });
    std::size_t first = 0;
    float best = p[0].x + p[0].y;
    for (std::size_t i = 1; i < 4; ++i) {
        const float s = p[i].x + p[i].y;
        if (s < best) { best = s; first = i; }
    }
    std::rotate(p.begin(), p.begin() + static_cast<std::ptrdiff_t>(first), p.end());
}

} // namespace juyadocscan
