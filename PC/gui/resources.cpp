/**
 * @file resources.cpp
 * @brief Localización de datos y ajustes.
 */
#include "resources.h"

#include <filesystem>

#include <glib.h>

#ifdef _WIN32
#include <windows.h>
#endif

#ifndef JUYADOCSCAN_DATADIR
#define JUYADOCSCAN_DATADIR "/usr/share/juyadocscan"
#endif

namespace juyadocscan::gui {

namespace fs = std::filesystem;

namespace {
fs::path executableDir()
{
#ifdef _WIN32
    wchar_t buf[MAX_PATH * 4];
    const DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(sizeof(buf) / sizeof(buf[0])));
    if (n == 0) return {};
    return fs::path(std::wstring(buf, n)).parent_path();
#else
    std::error_code ec;
    const fs::path exe = fs::read_symlink("/proc/self/exe", ec);
    return ec ? fs::path() : exe.parent_path();
#endif
}
} // namespace

std::string dataDir()
{
    static std::string cached;
    if (!cached.empty()) return cached;
    std::error_code ec;
    const fs::path exeDir = executableDir();
    if (!exeDir.empty()) {
        const fs::path p = exeDir / ".." / "share" / "juyadocscan";
        if (fs::is_directory(p / "lang", ec)) {
            cached = fs::weakly_canonical(p, ec).u8string();
            if (ec) cached = p.u8string();
            return cached;
        }
    }
    cached = JUYADOCSCAN_DATADIR;
    return cached;
}

std::string configDir()
{
    gchar* base = nullptr;
#ifdef _WIN32
    // g_get_user_config_dir() en Windows es la carpeta local; se usa %APPDATA% (perfil móvil).
    const gchar* appdata = g_getenv("APPDATA");
    base = g_build_filename(appdata != nullptr ? appdata : g_get_user_config_dir(), "DonatellaTech", "JuyaDocScan",
                            nullptr);
#else
    base = g_build_filename(g_get_user_config_dir(), "donatellatech", "juyadocscan", nullptr);
#endif
    gchar* utf8 = g_filename_to_utf8(base, -1, nullptr, nullptr, nullptr);
    std::string out = utf8 != nullptr ? utf8 : "";
    g_free(utf8);
    g_free(base);
    return out;
}

} // namespace juyadocscan::gui
