/**
 * @file filter_enhanced.cpp
 * @brief Filtro "mejorado": papel blanco y sin sombras, conservando el color.
 */
#include "background.h"
#include "juyadocscancore/filter.h"

namespace {
class EnhancedFilter final : public juyadocscan::Filter
{
  public:
    const char* id() const override { return "enhanced"; }
    int order() const override { return 10; }
    void apply(cv::Mat& img) const override
    {
        juyadocscan::modules::normalizeBackground(img);
        // Un poco más de contraste: el texto queda más oscuro sobre el papel blanco.
        img.convertTo(img, -1, 1.15, -38.0);
    }
};
} // namespace

JUYADOCSCAN_REGISTER_FILTER(EnhancedFilter);
