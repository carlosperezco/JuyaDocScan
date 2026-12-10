/**
 * @file image.cpp
 * @brief Carga, detección del documento y corrección de perspectiva.
 */
#include "juyadocscancore/image.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <vector>

#include <opencv2/core/version.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#if CV_VERSION_MAJOR >= 5
// OpenCV 5 movió la geometría 2D (contornos, getPerspectiveTransform...) al módulo geometry.
#include <opencv2/geometry.hpp>
#endif

#include "juyadocscancore/error.h"
#include "juyadocscancore/filter.h"

namespace juyadocscan {

namespace {
std::vector<std::uint8_t> readFile(const std::string& utf8Path)
{
    namespace fs = std::filesystem;
    std::ifstream in(fs::u8path(utf8Path), std::ios::binary | std::ios::ate);
    if (!in) throw Error(ErrorCode::ReadFailed, "cannot open " + utf8Path);
    const std::streamoff size = in.tellg();
    if (size <= 0) throw Error(ErrorCode::ReadFailed, "empty file " + utf8Path);
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    in.seekg(0);
    if (!in.read(reinterpret_cast<char*>(bytes.data()), size))
        throw Error(ErrorCode::ReadFailed, "cannot read " + utf8Path);
    return bytes;
}
} // namespace

cv::Mat loadImage(const std::string& utf8Path)
{
    const std::vector<std::uint8_t> bytes = readFile(utf8Path);
    return decodeImage(bytes.data(), bytes.size());
}

cv::Mat loadPreview(const std::string& utf8Path, int minSide, int maxSide)
{
    const std::vector<std::uint8_t> bytes = readFile(utf8Path);
    const cv::Mat buf(1, static_cast<int>(bytes.size()), CV_8UC1, const_cast<std::uint8_t*>(bytes.data()));
    cv::Mat img = cv::imdecode(buf, cv::IMREAD_REDUCED_COLOR_2);
    if (img.empty() || std::max(img.cols, img.rows) < minSide) img = decodeImage(bytes.data(), bytes.size());
    return downscale(img, maxSide);
}

cv::Mat decodeImage(const std::uint8_t* data, std::size_t size)
{
    if (data == nullptr || size == 0) throw Error(ErrorCode::DecodeFailed, "no data");
    const cv::Mat buf(1, static_cast<int>(size), CV_8UC1, const_cast<std::uint8_t*>(data));
    // IMREAD_COLOR aplica la orientación EXIF y siempre devuelve BGR de 8 bits.
    cv::Mat img = cv::imdecode(buf, cv::IMREAD_COLOR);
    if (img.empty()) throw Error(ErrorCode::DecodeFailed, "unsupported image format");
    return img;
}

cv::Mat downscale(const cv::Mat& img, int maxSide)
{
    const int longSide = std::max(img.cols, img.rows);
    if (maxSide <= 0 || longSide <= maxSide) return img;
    const double f = static_cast<double>(maxSide) / longSide;
    cv::Mat out;
    cv::resize(img, out, cv::Size(), f, f, cv::INTER_AREA);
    return out;
}

namespace {

/// Mediana de una imagen gris de 8 bits mediante histograma (una pasada).
int median8u(const cv::Mat& gray)
{
    int hist[256] = {0};
    for (int y = 0; y < gray.rows; ++y) {
        const std::uint8_t* row = gray.ptr<std::uint8_t>(y);
        for (int x = 0; x < gray.cols; ++x) ++hist[row[x]];
    }
    const int half = gray.rows * gray.cols / 2;
    int acc = 0;
    for (int i = 0; i < 256; ++i) {
        acc += hist[i];
        if (acc >= half) return i;
    }
    return 128;
}

/// Busca el mayor cuadrilátero convexo entre los contornos de una imagen binaria.
bool largestQuad(const cv::Mat& binary, double minArea, std::vector<cv::Point>& best)
{
    std::vector<std::vector<cv::Point>> contours;
    cv::findContours(binary, contours, cv::RETR_LIST, cv::CHAIN_APPROX_SIMPLE);
    double bestArea = minArea;
    bool found = false;
    std::vector<cv::Point> hull;
    std::vector<cv::Point> approx;
    for (const auto& c : contours) {
        // Descarte rápido por el rectángulo envolvente antes de cálculos más caros.
        if (cv::boundingRect(c).area() < bestArea) continue;
        cv::convexHull(c, hull);
        const double area = cv::contourArea(hull);
        if (area < bestArea) continue;
        cv::approxPolyDP(hull, approx, 0.02 * cv::arcLength(hull, true), true);
        if (approx.size() == 4 && cv::isContourConvex(approx)) {
            bestArea = area;
            best = approx;
            found = true;
        }
    }
    return found;
}

} // namespace

Quad detectDocument(const cv::Mat& img)
{
    if (img.empty()) return Quad::full();
    const cv::Mat small = downscale(img, 512);

    cv::Mat gray;
    if (small.channels() == 3) cv::cvtColor(small, gray, cv::COLOR_BGR2GRAY);
    else gray = small;
    cv::GaussianBlur(gray, gray, cv::Size(5, 5), 0);

    const double minArea = 0.20 * small.cols * small.rows;
    std::vector<cv::Point> quad;

    // 1) Bordes de Canny con umbrales a partir de la mediana (se adapta a la luz).
    const int med = median8u(gray);
    cv::Mat edges;
    cv::Canny(gray, edges, std::max(0.0, 0.66 * med), std::min(255.0, 1.33 * med));
    cv::dilate(edges, edges, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(3, 3)));
    bool found = largestQuad(edges, minArea, quad);

    // 2) Si no hubo suerte: umbral de Otsu (hoja clara sobre fondo oscuro o al revés).
    if (!found) {
        cv::Mat bin;
        cv::threshold(gray, bin, 0, 255, cv::THRESH_BINARY | cv::THRESH_OTSU);
        found = largestQuad(bin, minArea, quad);
    }
    if (!found) return Quad::full();

    Quad q;
    const float sx = 1.0f / static_cast<float>(small.cols);
    const float sy = 1.0f / static_cast<float>(small.rows);
    for (std::size_t i = 0; i < 4; ++i)
        q.p[i] = {static_cast<float>(quad[i].x) * sx, static_cast<float>(quad[i].y) * sy};
    q.sortCorners();
    q.clamp();
    return q.isValid() ? q : Quad::full();
}

namespace {
double dist(const cv::Point2f& a, const cv::Point2f& b)
{
    return std::hypot(static_cast<double>(a.x - b.x), static_cast<double>(a.y - b.y));
}

std::array<cv::Point2f, 4> toPixels(const Quad& q, int cols, int rows)
{
    std::array<cv::Point2f, 4> out;
    for (std::size_t i = 0; i < 4; ++i)
        out[i] = {q.p[i].x * static_cast<float>(cols), q.p[i].y * static_cast<float>(rows)};
    return out;
}
} // namespace

cv::Size naturalSize(const cv::Mat& src, const Quad& quad)
{
    const auto c = toPixels(quad, src.cols, src.rows);
    const double w = std::max(dist(c[0], c[1]), dist(c[3], c[2]));
    const double h = std::max(dist(c[0], c[3]), dist(c[1], c[2]));
    return {std::max(1, static_cast<int>(std::lround(w))), std::max(1, static_cast<int>(std::lround(h)))};
}

cv::Mat renderPage(const cv::Mat& src, const PageEdit& edit, int maxLongSide)
{
    if (src.empty()) throw Error(ErrorCode::DecodeFailed, "empty image");
    if (!edit.quad.isValid()) throw Error(ErrorCode::InvalidCorners, "invalid corners");
    const Filter* filter = FilterRegistry::find(edit.filterId);
    if (filter == nullptr) throw Error(ErrorCode::UnknownFilter, "unknown filter " + edit.filterId);

    cv::Size out = naturalSize(src, edit.quad);
    const int longSide = std::max(out.width, out.height);
    double scale = 1.0;
    if (maxLongSide > 0 && longSide > maxLongSide) {
        scale = static_cast<double>(maxLongSide) / longSide;
        out.width = std::max(1, static_cast<int>(std::lround(out.width * scale)));
        out.height = std::max(1, static_cast<int>(std::lround(out.height * scale)));
    }

    // Una reducción fuerte con interpolación bilineal produce dientes de sierra: si el
    // resultado es mucho menor que el original, primero se reduce con INTER_AREA.
    cv::Mat base = src;
    if (scale < 0.6) {
        const double f = std::min(1.0, scale * 1.25);
        cv::resize(src, base, cv::Size(), f, f, cv::INTER_AREA);
    }

    const auto s = toPixels(edit.quad, base.cols, base.rows);
    const cv::Point2f dst[4] = {{0.0f, 0.0f},
                                {static_cast<float>(out.width), 0.0f},
                                {static_cast<float>(out.width), static_cast<float>(out.height)},
                                {0.0f, static_cast<float>(out.height)}};
    const cv::Mat m = cv::getPerspectiveTransform(s.data(), dst);
    cv::Mat page;
    cv::warpPerspective(base, page, m, out, cv::INTER_LINEAR, cv::BORDER_REPLICATE);

    switch (((edit.quarterTurns % 4) + 4) % 4) {
    case 1: cv::rotate(page, page, cv::ROTATE_90_CLOCKWISE); break;
    case 2: cv::rotate(page, page, cv::ROTATE_180); break;
    case 3: cv::rotate(page, page, cv::ROTATE_90_COUNTERCLOCKWISE); break;
    default: break;
    }

    filter->apply(page);
    return page;
}

} // namespace juyadocscan
