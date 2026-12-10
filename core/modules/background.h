/**
 * @file background.h
 * @brief Utilidad compartida por los filtros: normalización del fondo del papel.
 */
#ifndef JUYADOCSCAN_MODULES_BACKGROUND_H
#define JUYADOCSCAN_MODULES_BACKGROUND_H

#include <opencv2/core.hpp>

namespace juyadocscan::modules {

/**
 * @brief Aclara el papel y quita sombras dividiendo por una estimación del fondo.
 *
 * El fondo se estima sobre una copia a 1/8 del tamaño: una dilatación borra el texto
 * (oscuro) y deja el papel; un desenfoque de mediana suaviza. Después
 * resultado = imagen × 255 / fondo. Coste: unas pocas pasadas lineales.
 *
 * @param img Imagen de 8 bits (1 o 3 canales); se modifica en su sitio.
 */
void normalizeBackground(cv::Mat& img);

} // namespace juyadocscan::modules

#endif
