/**
 * @file filter_gray.cpp
 * @brief Filtro "escala de grises" con fondo normalizado.
 */
#include <opencv2/imgproc.hpp>

#include "background.h"
#include "juyadocscancore/filter.h"

namespace {
class GrayFilter final : public juyadocscan::Filter
{
  public:
    const char* id() const override { return "gray"; }
    int order() const override { return 20; }
    void apply(cv::Mat& img) const override
    {
        if (img.channels() == 3) cv::cvtColor(img, img, cv::COLOR_BGR2GRAY);
        juyadocscan::modules::normalizeBackground(img);
    }
};
} // namespace

JUYADOCSCAN_REGISTER_FILTER(GrayFilter);
