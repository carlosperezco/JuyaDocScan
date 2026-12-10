/**
 * @file app.h
 * @brief Entrada de la interfaz gráfica (GTK 3).
 */
#ifndef JUYADOCSCAN_GUI_APP_H
#define JUYADOCSCAN_GUI_APP_H

#include <string>
#include <vector>

namespace juyadocscan::gui {

/**
 * @brief Inicia GTK, carga configuración e idioma y muestra la ventana principal.
 * @param files Imágenes que se abren al arrancar (UTF-8); puede estar vacío.
 * @return Código de salida del proceso.
 */
int run(const std::vector<std::string>& files);

} // namespace juyadocscan::gui

#endif
