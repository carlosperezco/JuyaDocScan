/**
 * @file pdf.h
 * @brief Construcción del PDF con qpdf: una página por imagen, JPEG sin recomprimir.
 *
 * Cada página se codifica en JPEG en cuanto se añade y solo se guardan esos bytes,
 * no la imagen decodificada: diez páginas ocupan unos pocos MB de memoria. El JPEG
 * se inserta tal cual en el PDF (filtro DCTDecode), que es la forma más rápida.
 */
#ifndef JUYADOCSCANCORE_PDF_H
#define JUYADOCSCANCORE_PDF_H

#include <memory>
#include <string>
#include <vector>

#include <opencv2/core.hpp>

namespace juyadocscan {

/// Tamaños de página admitidos.
enum class PageSize
{
    A4,     ///< 210 × 297 mm.
    Letter, ///< Carta, 8,5 × 11 pulgadas.
    Auto    ///< Del tamaño de la imagen: píxeles / ppp (PdfOptions::dpi). Sin márgenes.
};

/// Opciones del documento.
struct PdfOptions
{
    PageSize pageSize = PageSize::A4; ///< Tamaño de página.
    int jpegQuality = 85;             ///< Calidad JPEG (30..100).
    int dpi = 200;                    ///< Resolución máxima de las imágenes (100..600).
    std::string producer = "JuyaDocScan"; ///< Valor de /Producer en la información del PDF.
};

/// Identificador estable del tamaño ("a4", "letter" o "auto").
const char* pageSizeId(PageSize size) noexcept;

/// Convierte "a4"/"letter"/"auto" en PageSize; devuelve @p fallback si no lo reconoce.
PageSize pageSizeFromId(const std::string& id, PageSize fallback = PageSize::A4) noexcept;

/// Lado mayor, en píxeles, que tiene sentido para una página con estas opciones.
int maxPixelsForPage(const PdfOptions& opt) noexcept;

/// Página ya codificada (JPEG o mapa de 1 bit), lista para insertar en el PDF.
struct EncodedPage
{
    std::string data;     ///< Bytes JPEG o mapa de 1 bit empaquetado.
    int width = 0;        ///< Ancho en píxeles.
    int height = 0;       ///< Alto en píxeles.
    int channels = 3;     ///< 1 = gris, 3 = color.
    bool bilevel = false; ///< true = 1 bit por píxel (blanco y negro puro).
};

/**
 * @brief Codifica una página: 1 bit si solo tiene blanco y negro puros, JPEG si no.
 *
 * Es seguro llamarla desde varios hilos a la vez.
 *
 * @param page    Imagen BGR o gris de 8 bits (normalmente la de renderPage()).
 * @param quality Calidad JPEG.
 * @throws Error EncodeFailed.
 */
EncodedPage encodePage(const cv::Mat& page, int quality);

/**
 * @brief Acumula páginas y genera el PDF en memoria.
 *
 * Uso: addPage() por cada página, build() al final y clear() para olvidarlo todo.
 */
class PdfBuilder
{
  public:
    PdfBuilder();
    ~PdfBuilder();
    PdfBuilder(const PdfBuilder&) = delete;
    PdfBuilder& operator=(const PdfBuilder&) = delete;

    /// Codifica la página con encodePage() y la añade al final.
    void addPage(const cv::Mat& page, int quality);

    /// Añade una página ya codificada.
    void addEncoded(EncodedPage page);

    /// Número de páginas.
    std::size_t pageCount() const noexcept;

    /// Quita la página @p index (no hace nada si no existe).
    void removePage(std::size_t index);

    /// Mueve la página @p from a la posición @p to.
    void movePage(std::size_t from, std::size_t to);

    /**
     * @brief Genera el PDF.
     *
     * A4 y Carta: cada imagen se ajusta a la página manteniendo su proporción y
     * centrada; la orientación de la página (vertical u horizontal) sigue a la de la
     * imagen. Automático: cada página mide lo mismo que su imagen a PdfOptions::dpi.
     *
     * @return Bytes del PDF.
     * @throws Error NoPages o PdfFailed.
     */
    std::string build(const PdfOptions& opt) const;

    /// Libera todas las páginas.
    void clear() noexcept;

  private:
    struct Impl;
    std::unique_ptr<Impl> d_;
};

} // namespace juyadocscan

#endif // JUYADOCSCANCORE_PDF_H
