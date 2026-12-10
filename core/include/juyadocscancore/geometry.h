/**
 * @file geometry.h
 * @brief Tipos geométricos básicos del núcleo: punto y cuadrilátero normalizados.
 *
 * Las coordenadas son @b normalizadas (0..1 respecto al ancho y alto de la imagen
 * original). Así la interfaz puede trabajar sobre una vista previa reducida y el núcleo
 * aplicar las mismas esquinas a la imagen a resolución completa, sin conversiones.
 */
#ifndef JUYADOCSCANCORE_GEOMETRY_H
#define JUYADOCSCANCORE_GEOMETRY_H

#include <array>

namespace juyadocscan {

/// Punto en coordenadas normalizadas (0..1).
struct Point2
{
    float x = 0.0f; ///< Horizontal, 0 = borde izquierdo, 1 = borde derecho.
    float y = 0.0f; ///< Vertical, 0 = borde superior, 1 = borde inferior.
};

/**
 * @brief Cuadrilátero que delimita el documento dentro de la foto.
 *
 * Orden fijo de las esquinas: 0 = superior izquierda, 1 = superior derecha,
 * 2 = inferior derecha, 3 = inferior izquierda.
 */
struct Quad
{
    std::array<Point2, 4> p{{{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}}};

    /// Cuadrilátero que cubre toda la imagen.
    static Quad full() { return Quad{}; }

    /// Indica si el cuadrilátero es convexo y no degenerado (área mínima).
    bool isValid() const;

    /// Limita cada esquina al rango 0..1.
    void clamp();

    /// Reordena cuatro puntos cualesquiera como sup-izq, sup-der, inf-der, inf-izq.
    void sortCorners();
};

} // namespace juyadocscan

#endif // JUYADOCSCANCORE_GEOMETRY_H
