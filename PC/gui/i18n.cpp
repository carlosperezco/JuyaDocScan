/**
 * @file i18n.cpp
 * @brief Implementación de las traducciones.
 */
#include "i18n.h"

#include <glib.h>

#include "keyvalue.h"

namespace juyadocscan::gui {

namespace {
KeyValues g_strings;
KeyValues g_fallback;
std::string g_code = "en";
} // namespace

const std::vector<std::string>& availableLanguages()
{
    static const std::vector<std::string> langs = {"en", "es", "it"};
    return langs;
}

std::string systemLanguage()
{
    // g_get_language_names() tiene en cuenta LANGUAGE, LC_ALL, LANG y, en Windows,
    // el idioma de la interfaz del sistema.
    for (const gchar* const* n = g_get_language_names(); *n != nullptr; ++n) {
        const std::string name(*n);
        for (const auto& code : availableLanguages())
            if (name.compare(0, 2, code) == 0) return code;
    }
    return {};
}

std::string resolveLanguage(const std::string& preference, const std::string& fallback)
{
    auto known = [](const std::string& c) {
        for (const auto& code : availableLanguages())
            if (code == c) return true;
        return false;
    };
    if (known(preference)) return preference;
    const std::string sys = systemLanguage();
    if (!sys.empty()) return sys;
    return known(fallback) ? fallback : "en";
}

void loadLanguage(const std::string& langDir, const std::string& code)
{
    g_fallback = readKeyValues(langDir + "/en.lang");
    g_strings = code == "en" ? g_fallback : readKeyValues(langDir + "/" + code + ".lang");
    g_code = code;
}

const std::string& currentLanguage() { return g_code; }

const char* tr(const std::string& key)
{
    auto it = g_strings.find(key);
    if (it != g_strings.end()) return it->second.c_str();
    it = g_fallback.find(key);
    if (it != g_fallback.end()) return it->second.c_str();
    // Clave sin traducción: se guarda para devolver un puntero estable.
    return g_fallback.emplace(key, key).first->second.c_str();
}

std::string trf(const std::string& key, const std::vector<std::string>& args)
{
    std::string s = tr(key);
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string tag = "{" + std::to_string(i + 1) + "}";
        for (auto pos = s.find(tag); pos != std::string::npos; pos = s.find(tag, pos + args[i].size()))
            s.replace(pos, tag.size(), args[i]);
    }
    return s;
}

} // namespace juyadocscan::gui
