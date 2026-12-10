/**
 * @file app.cpp
 * @brief Arranque de la interfaz: configuración, idioma, icono y ventana.
 */
#include "app.h"

#include <gtk/gtk.h>

#include "i18n.h"
#include "keyvalue.h"
#include "main_window.h"
#include "resources.h"
#include "settings.h"

namespace juyadocscan::gui {

int run(const std::vector<std::string>& files)
{
    gtk_init(nullptr, nullptr);

    const std::string data = dataDir();
    const KeyValues conf = readKeyValues(data + "/config/app.conf");
    Settings settings = Settings::load();

    // Idioma: el elegido por el usuario; si no, el del sistema; si no está incluido,
    // el de app.conf (default_language); y en último caso, inglés.
    const auto def = conf.find("default_language");
    loadLanguage(data + "/lang", resolveLanguage(settings.language, def != conf.end() ? def->second : "en"));

    if (const auto it = conf.find("icon"); it != conf.end())
        gtk_window_set_default_icon_from_file((data + "/" + it->second).c_str(), nullptr);
    g_set_application_name(conf.count("title") != 0 ? conf.at("title").c_str() : "JuyaDocScan");

    MainWindow window(conf, settings);
    window.show();
    window.openFiles(files);
    gtk_main();
    return 0;
}

} // namespace juyadocscan::gui
