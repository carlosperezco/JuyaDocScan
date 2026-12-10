/**
 * @file settings.h
 * @brief Ajustes del usuario (idioma, página, calidad, resolución, filtro).
 *
 * No se guarda nada de los documentos (ni rutas ni imágenes): solo preferencias.
 */
#ifndef JUYADOCSCAN_GUI_SETTINGS_H
#define JUYADOCSCAN_GUI_SETTINGS_H

#include <string>

namespace juyadocscan::gui {

/// Preferencias del usuario.
struct Settings
{
    std::string language;          ///< "" = idioma del sistema.
    std::string pageSize = "a4";   ///< "a4" o "letter".
    int jpegQuality = 85;          ///< 30..100.
    int dpi = 200;                 ///< 100..600.
    std::string filter = "original"; ///< Filtro inicial de cada página nueva.

    /// Lee los ajustes; valores ausentes o inválidos se quedan por defecto.
    static Settings load();

    /// Guarda los ajustes. Devuelve false si no se pudo escribir.
    bool save() const;
};

} // namespace juyadocscan::gui

#endif
