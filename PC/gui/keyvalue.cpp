/**
 * @file keyvalue.cpp
 * @brief Implementación del formato "clave = valor".
 */
#include "keyvalue.h"

#include <glib.h>

namespace juyadocscan::gui {

namespace {
std::string trim(const std::string& s)
{
    const auto b = s.find_first_not_of(" \t\r");
    if (b == std::string::npos) return {};
    const auto e = s.find_last_not_of(" \t\r");
    return s.substr(b, e - b + 1);
}

std::string unescape(const std::string& s)
{
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == 'n') { out += '\n'; ++i; }
        else out += s[i];
    }
    return out;
}

std::string escape(const std::string& s)
{
    std::string out;
    for (char c : s) {
        if (c == '\n') out += "\\n";
        else if (c != '\r') out += c;
    }
    return out;
}
} // namespace

KeyValues readKeyValues(const std::string& utf8Path)
{
    KeyValues kv;
    gchar* contents = nullptr;
    gsize length = 0;
    gchar* path = g_filename_from_utf8(utf8Path.c_str(), -1, nullptr, nullptr, nullptr);
    const bool ok = path != nullptr && g_file_get_contents(path, &contents, &length, nullptr);
    g_free(path);
    if (!ok) return kv;

    std::string text(contents, length);
    g_free(contents);
    if (text.size() >= 3 && text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3); // BOM

    std::size_t pos = 0;
    while (pos <= text.size()) {
        std::size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        const std::string line = trim(text.substr(pos, end - pos));
        pos = end + 1;
        if (line.empty() || line[0] == '#') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        kv[trim(line.substr(0, eq))] = unescape(trim(line.substr(eq + 1)));
    }
    return kv;
}

bool writeKeyValues(const std::string& utf8Path, const KeyValues& values)
{
    std::string text;
    for (const auto& [k, v] : values) text += k + " = " + escape(v) + "\n";
    gchar* path = g_filename_from_utf8(utf8Path.c_str(), -1, nullptr, nullptr, nullptr);
    if (path == nullptr) return false;
    gchar* dir = g_path_get_dirname(path);
    g_mkdir_with_parents(dir, 0700);
    g_free(dir);
    // Archivo de ajustes propio del programa: se reemplaza de forma atómica.
    const bool ok = g_file_set_contents(path, text.c_str(), static_cast<gssize>(text.size()), nullptr);
    g_free(path);
    return ok;
}

} // namespace juyadocscan::gui
