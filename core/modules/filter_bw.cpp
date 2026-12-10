/**
 * @file filter_bw.cpp
 * @brief Filtro "blanco y negro" para documentos de texto.
 *
 * Umbral adaptativo por media local (cv::adaptiveThreshold, que usa un filtro de caja:
 * coste lineal, independiente del tamaño de la ventana). El resultado solo tiene 0 y
 * 255, así que el PDF lo guarda en 1 bit por píxel.
 */
#include <algorithm>

#include <opencv2/imgproc.hpp>

#include "juyadocscancore/filter.h"

namespace {
class BlackWhiteFilter final : public juyadocscan::Filter
{
  public:
    const char* id() const override { return "bw"; }
    int order() const override { return 30; }
    void apply(cv::Mat& img) const override
    {
        if (img.channels() == 3) cv::cvtColor(img, img, cv::COLOR_BGR2GRAY);
        const int block = std::max(15, (std::min(img.cols, img.rows) / 30) | 1);
        cv::adaptiveThreshold(img, img, 255, cv::ADAPTIVE_THRESH_MEAN_C, cv::THRESH_BINARY, block, 15);
    }
};
} // namespace

JUYADOCSCAN_REGISTER_FILTER(BlackWhiteFilter);
