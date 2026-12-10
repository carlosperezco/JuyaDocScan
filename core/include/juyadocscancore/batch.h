/**
 * @file batch.h
 * @brief Procesado en paralelo de varias páginas desde archivos.
 */
#ifndef JUYADOCSCANCORE_BATCH_H
#define JUYADOCSCANCORE_BATCH_H

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "image.h"
#include "pdf.h"

namespace juyadocscan {

/// Una página por procesar: archivo de origen y sus ajustes.
struct FileJob
{
    std::string path; ///< Ruta UTF-8 de la imagen original.
    PageEdit edit;    ///< Esquinas, giro y filtro.
};

/**
 * @brief Lee, endereza, filtra y codifica varias páginas en paralelo.
 *
 * Usa un hilo por núcleo del procesador (cada página es independiente: lectura,
 * decodificación JPEG, transformación y codificación). Las páginas se añaden a
 * @p builder en el mismo orden que @p jobs. Solo hay en memoria, como mucho, una imagen
 * decodificada por hilo.
 *
 * @param progress Se llama (desde cualquier hilo) con el número de páginas terminadas.
 * @throws Error El primer error encontrado; en ese caso no se añade ninguna página.
 */
void addFilesParallel(PdfBuilder& builder, const std::vector<FileJob>& jobs, const PdfOptions& opt,
                      const std::function<void(std::size_t done)>& progress = {});

} // namespace juyadocscan

#endif // JUYADOCSCANCORE_BATCH_H
