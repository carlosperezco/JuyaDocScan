/**
 * @file keyvalue.h
 * @brief Lectura y escritura de archivos de texto "clave = valor" (UTF-8).
 *
 * Formato: una entrada por línea; las líneas vacías y las que empiezan por '#' se
 * ignoran; los espacios alrededor de la clave y del valor se recortan; en el valor,
 * "\n" significa salto de línea. Lo usan app.conf, los idiomas y los ajustes.
 */
#ifndef JUYADOCSCAN_GUI_KEYVALUE_H
#define JUYADOCSCAN_GUI_KEYVALUE_H

#include <map>
#include <string>

namespace juyadocscan::gui {

using KeyValues = std::map<std::string, std::string>;

/// Lee un archivo; devuelve un mapa vacío si no existe o no se puede leer.
KeyValues readKeyValues(const std::string& utf8Path);

/// Escribe el mapa de forma atómica (archivo temporal + renombrado). Devuelve false si falla.
bool writeKeyValues(const std::string& utf8Path, const KeyValues& values);

} // namespace juyadocscan::gui

#endif
