/**
 * @file error.h
 * @brief Errores del núcleo con código estable para que la interfaz los traduzca.
 *
 * El núcleo no muestra mensajes: lanza juyadocscan::Error con un código (ErrorCode) y un
 * detalle técnico en inglés. La interfaz traduce el código con la clave devuelta por
 * errorKey() (por ejemplo, "error.decode") y puede añadir el detalle.
 */
#ifndef JUYADOCSCANCORE_ERROR_H
#define JUYADOCSCANCORE_ERROR_H

#include <stdexcept>
#include <string>

namespace juyadocscan {

/// Códigos de error del núcleo.
enum class ErrorCode
{
    ReadFailed,     ///< No se pudo leer el archivo de entrada.
    DecodeFailed,   ///< El archivo no es una imagen reconocida.
    InvalidCorners, ///< Las esquinas no forman un cuadrilátero válido.
    EncodeFailed,   ///< No se pudo codificar la página en JPEG.
    PdfFailed,      ///< qpdf no pudo generar el documento.
    WriteFailed,    ///< No se pudo crear el archivo de salida.
    NoPages,        ///< Se pidió un PDF sin páginas.
    UnknownFilter   ///< El identificador de filtro no existe.
};

/// Excepción del núcleo.
class Error : public std::runtime_error
{
  public:
    Error(ErrorCode code, const std::string& detail)
        : std::runtime_error(detail), code_(code) {}

    /// Código del error.
    ErrorCode code() const noexcept { return code_; }

  private:
    ErrorCode code_;
};

/// Clave de traducción del código ("error.read", "error.decode", ...).
const char* errorKey(ErrorCode code) noexcept;

} // namespace juyadocscan

#endif // JUYADOCSCANCORE_ERROR_H
