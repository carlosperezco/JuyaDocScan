/**
 * @file core.h
 * @brief Cabecera única del núcleo de JuyaDocScan.
 *
 * El núcleo no depende de ninguna interfaz gráfica. Lo usan la aplicación GTK de PC,
 * su modo de línea de órdenes y cualquier otra interfaz de JuyaDocScan.
 *
 * Flujo típico:
 * @code
 *   cv::Mat src = juyadocscan::loadImage("foto.jpg");
 *   juyadocscan::PageEdit edit;
 *   edit.quad = juyadocscan::detectDocument(src);
 *   juyadocscan::PdfOptions opt;
 *   juyadocscan::PdfBuilder pdf;
 *   pdf.addPage(juyadocscan::renderPage(src, edit, juyadocscan::maxPixelsForPage(opt)), opt.jpegQuality);
 *   juyadocscan::writeNewFile("documento.pdf", pdf.build(opt));
 * @endcode
 */
#ifndef JUYADOCSCANCORE_CORE_H
#define JUYADOCSCANCORE_CORE_H

#include "batch.h"
#include "error.h"
#include "files.h"
#include "filter.h"
#include "geometry.h"
#include "image.h"
#include "pdf.h"

namespace juyadocscan {

/// Inicializa OpenCV para máxima velocidad (optimizaciones SIMD y hilos).
void initCore() noexcept;

} // namespace juyadocscan

#endif // JUYADOCSCANCORE_CORE_H
