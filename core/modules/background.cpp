/**
 * @file background.cpp
 * @brief Normalización del fondo del papel.
 */
#include "background.h"

#include <algorithm>

#include <opencv2/imgproc.hpp>

namespace juyadocscan::modules {

void normalizeBackground(cv::Mat& img)
{
    cv::Mat small;
    const double f = 1.0 / 8.0;
    cv::resize(img, small, cv::Size(), f, f, cv::INTER_AREA);
    if (small.empty() || std::min(small.cols, small.rows) < 8) return;
    // Núcleo proporcional al tamaño: debe ser mayor que el grosor de las letras.
    const int k = std::max(3, (std::min(small.cols, small.rows) / 40) | 1);
    cv::dilate(small, small, cv::getStructuringElement(cv::MORPH_RECT, cv::Size(k, k)));
    cv::medianBlur(small, small, 5);
    cv::Mat bg;
    cv::resize(small, bg, img.size(), 0, 0, cv::INTER_LINEAR);
    cv::divide(img, bg, img, 255.0);
}

} // namespace juyadocscan::modules
