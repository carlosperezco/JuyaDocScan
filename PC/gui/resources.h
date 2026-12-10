/**
 * @file resources.h
 * @brief Rutas de datos del programa y de ajustes del usuario.
 */
#ifndef JUYADOCSCAN_GUI_RESOURCES_H
#define JUYADOCSCAN_GUI_RESOURCES_H

#include <string>

namespace juyadocscan::gui {

/**
 * @brief Carpeta de datos (config, lang, assets).
 *
 * Busca, por orden: <carpeta del ejecutable>/../share/juyadocscan (compilación e
 * instalación en Windows y Linux) y la ruta de instalación fijada al compilar.
 */
std::string dataDir();

/// Carpeta de ajustes: %APPDATA%\DonatellaTech\JuyaDocScan o ~/.config/donatellatech/juyadocscan.
std::string configDir();

} // namespace juyadocscan::gui

#endif
