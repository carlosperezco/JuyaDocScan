/**
 * @file image.h
 * @brief Carga de imágenes, detección del documento y corrección de perspectiva.
 *
 * Todas las funciones trabajan con cv::Mat BGR de 8 bits. La interfaz no necesita
 * saber nada de OpenCV más allá de copiar píxeles para mostrarlos.
 */
#ifndef JUYADOCSCANCORE_IMAGE_H
#define JUYADOCSCANCORE_IMAGE_H

#include <cstddef>
#include <cstdint>
#include <string>

#include <opencv2/core.hpp>

#include "geometry.h"

namespace juyadocscan {

/// Ajustes de una página: esquinas, giro y filtro.
struct PageEdit
{
    Quad quad;                       ///< Esquinas del documento (normalizadas).
    int quarterTurns = 0;            ///< Giro en cuartos de vuelta a la derecha (0..3).
    std::string filterId = "original"; ///< Identificador del filtro.
};

/**
 * @brief Lee y decodifica una imagen desde disco.
 *
 * Lee los bytes con std::filesystem (rutas UTF-8 válidas también en Windows, donde
 * cv::imread falla con caracteres no ASCII) y decodifica con cv::imdecode, que
 * aplica la orientación EXIF de las fotos de cámara.
 *
 * @param utf8Path Ruta en UTF-8.
 * @return Imagen BGR.
 * @throws Error ReadFailed o DecodeFailed.
 */
cv::Mat loadImage(const std::string& utf8Path);

/**
 * @brief Lee una imagen para mostrarla: lado mayor de al menos @p minSide y como
 *        mucho @p maxSide.
 *
 * Primero decodifica a la mitad de tamaño (en JPEG la reducción se hace dentro del
 * decodificador, en el dominio DCT, y es mucho más rápida que decodificar entera y
 * reducir). Solo si el resultado queda por debajo de @p minSide decodifica entera.
 *
 * @throws Error ReadFailed o DecodeFailed.
 */
cv::Mat loadPreview(const std::string& utf8Path, int minSide, int maxSide);

/**
 * @brief Decodifica una imagen que ya está en memoria (JPEG de la cámara, etc.).
 * @throws Error DecodeFailed.
 */
cv::Mat decodeImage(const std::uint8_t* data, std::size_t size);

/**
 * @brief Reduce la imagen para que su lado mayor no pase de @p maxSide.
 *
 * Usa INTER_AREA (la interpolación correcta para reducir). Si ya es pequeña devuelve
 * la misma imagen sin copiar.
 */
cv::Mat downscale(const cv::Mat& img, int maxSide);

/**
 * @brief Propone las esquinas del documento.
 *
 * Una sola pasada ligera sobre una copia reducida (lado mayor 512 px): gris,
 * desenfoque, Canny, dilatación, contornos y aproximación poligonal. Se elige el
 * cuadrilátero convexo de mayor área. Sin iteraciones ni procesos pesados: en un
 * teléfono tarda unos pocos milisegundos. Si no encuentra uno razonable (menos del
 * 20 % de la imagen) devuelve la imagen completa para que el usuario ajuste a mano.
 */
Quad detectDocument(const cv::Mat& img);

/**
 * @brief Tamaño natural (en píxeles) del documento enderezado según las esquinas.
 */
cv::Size naturalSize(const cv::Mat& src, const Quad& quad);

/**
 * @brief Endereza, gira y filtra una página.
 *
 * @param src         Imagen original BGR.
 * @param edit        Esquinas, giro y filtro.
 * @param maxLongSide Lado mayor máximo del resultado (0 = sin límite). Se calcula la
 *                    transformación directamente al tamaño final, así no se hace un
 *                    reescalado aparte.
 * @return Página en BGR o en gris (según el filtro).
 * @throws Error InvalidCorners o UnknownFilter.
 */
cv::Mat renderPage(const cv::Mat& src, const PageEdit& edit, int maxLongSide);

} // namespace juyadocscan

#endif // JUYADOCSCANCORE_IMAGE_H
