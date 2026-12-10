/**
 * @file settings.cpp
 * @brief Lectura y escritura de los ajustes.
 */
#include "settings.h"

#include <algorithm>
#include <cstdlib>

#include "keyvalue.h"
#include "resources.h"

namespace juyadocscan::gui {

namespace {
std::string settingsPath() { return configDir() + "/settings.conf"; }

int toInt(const KeyValues& kv, const char* key, int def, int lo, int hi)
{
    const auto it = kv.find(key);
    if (it == kv.end()) return def;
    const int v = std::atoi(it->second.c_str());
    return v < lo || v > hi ? def : v;
}
} // namespace

Settings Settings::load()
{
    Settings s;
    const KeyValues kv = readKeyValues(settingsPath());
    if (auto it = kv.find("language"); it != kv.end()) s.language = it->second;
    if (auto it = kv.find("page_size"); it != kv.end() && (it->second == "a4" || it->second == "letter" || it->second == "auto"))
        s.pageSize = it->second;
    if (auto it = kv.find("filter"); it != kv.end() && !it->second.empty()) s.filter = it->second;
    s.jpegQuality = toInt(kv, "jpeg_quality", s.jpegQuality, 30, 100);
    s.dpi = toInt(kv, "dpi", s.dpi, 100, 600);
    return s;
}

bool Settings::save() const
{
    KeyValues kv;
    kv["language"] = language;
    kv["page_size"] = pageSize;
    kv["jpeg_quality"] = std::to_string(jpegQuality);
    kv["dpi"] = std::to_string(dpi);
    kv["filter"] = filter;
    return writeKeyValues(settingsPath(), kv);
}

} // namespace juyadocscan::gui
