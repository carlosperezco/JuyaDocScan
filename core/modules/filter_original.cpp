/**
 * @file filter_original.cpp
 * @brief Filtro "original": deja la página como sale de la corrección de perspectiva.
 */
#include "juyadocscancore/filter.h"

namespace {
class OriginalFilter final : public juyadocscan::Filter
{
  public:
    const char* id() const override { return "original"; }
    int order() const override { return 0; }
    void apply(cv::Mat&) const override {}
};
} // namespace

JUYADOCSCAN_REGISTER_FILTER(OriginalFilter);
