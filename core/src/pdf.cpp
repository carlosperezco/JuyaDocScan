/**
 * @file pdf.cpp
 * @brief Generación del PDF con qpdf.
 *
 * Cada página es un XObject de imagen:
 *  - Fotos en color o en gris: JPEG insertado tal cual (/DCTDecode), sin recomprimir.
 *  - Páginas en blanco y negro puro: mapa de 1 bit comprimido con Flate por qpdf; el
 *    texto queda nítido (sin los halos del JPEG) y el archivo es mucho más pequeño.
 */
#include "juyadocscancore/pdf.h"

#include <algorithm>
#include <cstdio>
#include <string>

#include <opencv2/imgcodecs.hpp>

#include <qpdf/Buffer.hh>
#include <qpdf/QPDF.hh>
#include <qpdf/QPDFObjectHandle.hh>
#include <qpdf/QPDFPageDocumentHelper.hh>
#include <qpdf/QPDFPageObjectHelper.hh>
#include <qpdf/QPDFWriter.hh>

#include "juyadocscancore/error.h"

namespace juyadocscan {

const char* pageSizeId(PageSize size) noexcept
{
    switch (size) {
    case PageSize::Letter: return "letter";
    case PageSize::Auto: return "auto";
    case PageSize::A4: break;
    }
    return "a4";
}

PageSize pageSizeFromId(const std::string& id, PageSize fallback) noexcept
{
    if (id == "a4") return PageSize::A4;
    if (id == "letter") return PageSize::Letter;
    if (id == "auto") return PageSize::Auto;
    return fallback;
}

namespace {

/// Tamaño de página en puntos PDF (1/72 de pulgada), en vertical. Auto usa A4 como
/// referencia para limitar la resolución de las imágenes.
void pagePoints(PageSize size, double& w, double& h)
{
    if (size == PageSize::Letter) { w = 612.0; h = 792.0; }
    else { w = 595.2756; h = 841.8898; } // 210 × 297 mm
}

/// Devuelve true si la imagen gris solo contiene 0 y 255 (sale al primer gris intermedio).
bool isBinary(const cv::Mat& gray)
{
    for (int y = 0; y < gray.rows; ++y) {
        const unsigned char* r = gray.ptr<unsigned char>(y);
        for (int x = 0; x < gray.cols; ++x)
            if (r[x] != 0 && r[x] != 255) return false;
    }
    return true;
}

/// Empaqueta una imagen binaria en 1 bit por píxel (bit alto primero, 1 = blanco).
std::string packBits(const cv::Mat& gray)
{
    const int stride = (gray.cols + 7) / 8;
    std::string out(static_cast<std::size_t>(stride) * static_cast<std::size_t>(gray.rows), '\0');
    for (int y = 0; y < gray.rows; ++y) {
        const unsigned char* r = gray.ptr<unsigned char>(y);
        unsigned char* o = reinterpret_cast<unsigned char*>(&out[static_cast<std::size_t>(y) * static_cast<std::size_t>(stride)]);
        int x = 0;
        for (; x + 8 <= gray.cols; x += 8, ++o) {
            *o = static_cast<unsigned char>(((r[x] & 1) << 7) | ((r[x + 1] & 1) << 6) | ((r[x + 2] & 1) << 5) |
                                            ((r[x + 3] & 1) << 4) | ((r[x + 4] & 1) << 3) | ((r[x + 5] & 1) << 2) |
                                            ((r[x + 6] & 1) << 1) | (r[x + 7] & 1));
        }
        if (x < gray.cols) {
            unsigned char b = 0;
            for (int bit = 7; x < gray.cols; ++x, --bit) b |= static_cast<unsigned char>((r[x] & 1) << bit);
            *o = b;
        }
    }
    return out;
}

/// Número real con pocos decimales para el flujo de contenido.
std::string num(double v)
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.4f", v);
    return buf;
}

} // namespace

int maxPixelsForPage(const PdfOptions& opt) noexcept
{
    double w = 0.0;
    double h = 0.0;
    pagePoints(opt.pageSize, w, h);
    const int dpi = std::min(600, std::max(72, opt.dpi));
    return static_cast<int>(h / 72.0 * dpi + 0.5);
}

EncodedPage encodePage(const cv::Mat& page, int quality)
{
    if (page.empty() || page.depth() != CV_8U || (page.channels() != 1 && page.channels() != 3))
        throw Error(ErrorCode::EncodeFailed, "page must be 8-bit gray or BGR");

    EncodedPage p;
    p.width = page.cols;
    p.height = page.rows;
    p.channels = page.channels();

    if (p.channels == 1 && isBinary(page)) {
        p.bilevel = true;
        p.data = packBits(page);
    } else {
        std::vector<unsigned char> jpeg;
        const std::vector<int> params = {cv::IMWRITE_JPEG_QUALITY, std::min(100, std::max(30, quality)),
                                         cv::IMWRITE_JPEG_OPTIMIZE, 1};
        if (!cv::imencode(".jpg", page, jpeg, params) || jpeg.empty())
            throw Error(ErrorCode::EncodeFailed, "JPEG encoding failed");
        p.data.assign(reinterpret_cast<const char*>(jpeg.data()), jpeg.size());
    }
    return p;
}

struct PdfBuilder::Impl
{
    std::vector<EncodedPage> pages;
};

PdfBuilder::PdfBuilder() : d_(std::make_unique<Impl>()) {}
PdfBuilder::~PdfBuilder() = default;

void PdfBuilder::addPage(const cv::Mat& page, int quality) { d_->pages.push_back(encodePage(page, quality)); }

void PdfBuilder::addEncoded(EncodedPage page) { d_->pages.push_back(std::move(page)); }

std::size_t PdfBuilder::pageCount() const noexcept { return d_->pages.size(); }

void PdfBuilder::removePage(std::size_t index)
{
    if (index < d_->pages.size()) d_->pages.erase(d_->pages.begin() + static_cast<std::ptrdiff_t>(index));
}

void PdfBuilder::movePage(std::size_t from, std::size_t to)
{
    auto& v = d_->pages;
    if (from >= v.size() || to >= v.size() || from == to) return;
    EncodedPage tmp = std::move(v[from]);
    v.erase(v.begin() + static_cast<std::ptrdiff_t>(from));
    v.insert(v.begin() + static_cast<std::ptrdiff_t>(to), std::move(tmp));
}

void PdfBuilder::clear() noexcept
{
    d_->pages.clear();
    d_->pages.shrink_to_fit();
}

std::string PdfBuilder::build(const PdfOptions& opt) const
{
    if (d_->pages.empty()) throw Error(ErrorCode::NoPages, "no pages");
    try {
        QPDF pdf;
        pdf.emptyPDF();
        QPDFPageDocumentHelper pages(pdf);

        double pw = 0.0;
        double ph = 0.0;
        pagePoints(opt.pageSize, pw, ph);

        for (const EncodedPage& sp : d_->pages) {
            // Orientación de la página según la imagen.
            double w = pw;
            double h = ph;
            if (opt.pageSize == PageSize::Auto) {
                // Página del tamaño de la imagen a la resolución elegida.
                const double dpi = std::min(600, std::max(72, opt.dpi));
                w = sp.width * 72.0 / dpi;
                h = sp.height * 72.0 / dpi;
            } else if (sp.width > sp.height) {
                std::swap(w, h);
            }

            // Imagen ajustada y centrada, conservando la proporción.
            const double s = std::min(w / sp.width, h / sp.height);
            const double iw = sp.width * s;
            const double ih = sp.height * s;
            const double ix = (w - iw) * 0.5;
            const double iy = (h - ih) * 0.5;

            QPDFObjectHandle image = pdf.newStream();
            QPDFObjectHandle dict = image.getDict();
            dict.replaceKey("/Type", QPDFObjectHandle::newName("/XObject"));
            dict.replaceKey("/Subtype", QPDFObjectHandle::newName("/Image"));
            dict.replaceKey("/Width", QPDFObjectHandle::newInteger(sp.width));
            dict.replaceKey("/Height", QPDFObjectHandle::newInteger(sp.height));
            dict.replaceKey("/ColorSpace",
                            QPDFObjectHandle::newName(sp.channels == 1 ? "/DeviceGray" : "/DeviceRGB"));
            if (!sp.bilevel) {
                dict.replaceKey("/BitsPerComponent", QPDFObjectHandle::newInteger(8));
                // Datos ya codificados: qpdf los copia tal cual.
                image.replaceStreamData(sp.data, QPDFObjectHandle::newName("/DCTDecode"),
                                        QPDFObjectHandle::newNull());
            } else {
                dict.replaceKey("/BitsPerComponent", QPDFObjectHandle::newInteger(1));
                // Datos sin filtro: QPDFWriter los comprime con Flate al escribir.
                image.replaceStreamData(sp.data, QPDFObjectHandle::newNull(), QPDFObjectHandle::newNull());
            }

            const std::string content = "q " + num(iw) + " 0 0 " + num(ih) + " " + num(ix) + " " + num(iy) +
                                        " cm /Im0 Do Q\n";

            QPDFObjectHandle xobjects = QPDFObjectHandle::newDictionary();
            xobjects.replaceKey("/Im0", image);
            QPDFObjectHandle resources = QPDFObjectHandle::newDictionary();
            resources.replaceKey("/XObject", xobjects);

            QPDFObjectHandle page = pdf.makeIndirectObject(QPDFObjectHandle::newDictionary());
            page.replaceKey("/Type", QPDFObjectHandle::newName("/Page"));
            page.replaceKey("/MediaBox", QPDFObjectHandle::newArray(QPDFObjectHandle::Rectangle(0, 0, w, h)));
            page.replaceKey("/Contents", pdf.newStream(content));
            page.replaceKey("/Resources", resources);
            pages.addPage(QPDFPageObjectHelper(page), false);
        }

        QPDFObjectHandle info = pdf.makeIndirectObject(QPDFObjectHandle::newDictionary());
        info.replaceKey("/Producer", QPDFObjectHandle::newUnicodeString(opt.producer));
        pdf.getTrailer().replaceKey("/Info", info);

        QPDFWriter writer(pdf);
        writer.setOutputMemory();
        writer.setCompressStreams(true);
        writer.setObjectStreamMode(qpdf_o_generate); // tablas más compactas (PDF 1.5)
        writer.write();
        const std::shared_ptr<Buffer> buf = writer.getBufferSharedPointer();
        return std::string(reinterpret_cast<const char*>(buf->getBuffer()), buf->getSize());
    } catch (const Error&) {
        throw;
    } catch (const std::exception& e) {
        throw Error(ErrorCode::PdfFailed, e.what());
    }
}

} // namespace juyadocscan
