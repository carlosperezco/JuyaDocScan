/**
 * @file i18n.h
 * @brief Traducciones de la interfaz (lang/<código>.lang).
 */
#ifndef JUYADOCSCAN_GUI_I18N_H
#define JUYADOCSCAN_GUI_I18N_H

#include <string>
#include <vector>

namespace juyadocscan::gui {

/// Idiomas incluidos, en el orden en que aparecen en las preferencias.
const std::vector<std::string>& availableLanguages();

/// Idioma del sistema si está incluido; si no, cadena vacía.
std::string systemLanguage();

/**
 * @brief Idioma efectivo: @p preference si está incluido; si está vacío, el del
 *        sistema; si no está incluido, @p fallback; y en último caso "en".
 */
std::string resolveLanguage(const std::string& preference, const std::string& fallback);

/**
 * @brief Carga el idioma @p code desde @p langDir. Las claves que falten se toman del
 *        inglés, y si tampoco están se muestra la clave.
 */
void loadLanguage(const std::string& langDir, const std::string& code);

/// Código del idioma cargado ("es", "en", "it").
const std::string& currentLanguage();

/// Texto traducido de @p key. El puntero es válido mientras no se cambie de idioma.
const char* tr(const std::string& key);

/// Texto traducido con "{1}", "{2}"... sustituidos por los argumentos.
std::string trf(const std::string& key, const std::vector<std::string>& args);

} // namespace juyadocscan::gui

#endif
