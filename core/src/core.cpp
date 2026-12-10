/**
 * @file core.cpp
 * @brief Inicialización del núcleo.
 */
#include "juyadocscancore/core.h"

#include <opencv2/core/utility.hpp>

namespace juyadocscan {

void initCore() noexcept
{
    cv::setUseOptimized(true);
}

} // namespace juyadocscan
