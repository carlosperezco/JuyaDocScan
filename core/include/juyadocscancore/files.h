/**
 * @file files.h
 * @brief Escritura de archivos sin sobrescribir nunca.
 *
 * El archivo se crea de forma atómica con O_CREAT|O_EXCL (o su equivalente en
 * Windows): si ya existe, el sistema operativo rechaza la creación y se prueba el
 * siguiente nombre ("nombre (2).pdf", "nombre (3).pdf", ...). No hay ventana de
 * tiempo entre comprobar y crear en la que otro programa pueda colarse.
 */
#ifndef JUYADOCSCANCORE_FILES_H
#define JUYADOCSCANCORE_FILES_H

#include <string>

namespace juyadocscan {

/**
 * @brief Nombre base con fecha y hora local: "<prefijo>_AAAA-MM-DD_HHMMSS".
 * @param prefix Prefijo (traducido por la interfaz, p. ej. "documento").
 */
std::string timestampedName(const std::string& prefix);

/**
 * @brief Escribe @p data en un archivo nuevo, sin sobrescribir nunca.
 *
 * @param utf8Path Ruta deseada (UTF-8). Si existe, se añade " (2)", " (3)", ...
 *                 antes de la extensión.
 * @param data     Contenido.
 * @return Ruta realmente escrita (UTF-8).
 * @throws Error WriteFailed.
 */
std::string writeNewFile(const std::string& utf8Path, const std::string& data);

} // namespace juyadocscan

#endif // JUYADOCSCANCORE_FILES_H
