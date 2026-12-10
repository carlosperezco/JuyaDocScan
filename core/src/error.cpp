/**
 * @file error.cpp
 * @brief Claves de traducción de los códigos de error.
 */
#include "juyadocscancore/error.h"

namespace juyadocscan {

const char* errorKey(ErrorCode code) noexcept
{
    switch (code) {
    case ErrorCode::ReadFailed: return "error.read";
    case ErrorCode::DecodeFailed: return "error.decode";
    case ErrorCode::InvalidCorners: return "error.corners";
    case ErrorCode::EncodeFailed: return "error.encode";
    case ErrorCode::PdfFailed: return "error.pdf";
    case ErrorCode::WriteFailed: return "error.write";
    case ErrorCode::NoPages: return "error.nopages";
    case ErrorCode::UnknownFilter: return "error.filter";
    }
    return "error.unknown";
}

} // namespace juyadocscan
