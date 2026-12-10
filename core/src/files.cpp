/**
 * @file files.cpp
 * @brief Creación atómica de archivos nuevos (nunca sobrescribe).
 */
#include "juyadocscancore/files.h"

#include <cerrno>
#include <ctime>
#include <filesystem>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <sys/stat.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "juyadocscancore/error.h"

namespace juyadocscan {

namespace fs = std::filesystem;

std::string timestampedName(const std::string& prefix)
{
    const std::time_t now = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &now);
#else
    localtime_r(&now, &tm);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d_%H%M%S", &tm);
    return prefix + "_" + buf;
}

namespace {

/// Abre @p path solo si no existe. Devuelve el descriptor, o -1 (errno = EEXIST si existía).
int openExclusive(const fs::path& path)
{
#ifdef _WIN32
    return _wopen(path.c_str(), _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY, _S_IREAD | _S_IWRITE);
#else
    return ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0644);
#endif
}

bool writeAll(int fd, const std::string& data)
{
    std::size_t done = 0;
    while (done < data.size()) {
        const std::size_t chunk = std::min<std::size_t>(data.size() - done, 1u << 30);
#ifdef _WIN32
        const int n = _write(fd, data.data() + done, static_cast<unsigned int>(chunk));
#else
        const ssize_t n = ::write(fd, data.data() + done, chunk);
#endif
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        done += static_cast<std::size_t>(n);
    }
    return true;
}

int closeFd(int fd)
{
#ifdef _WIN32
    return _close(fd);
#else
    return ::close(fd);
#endif
}

} // namespace

std::string writeNewFile(const std::string& utf8Path, const std::string& data)
{
    const fs::path wanted = fs::u8path(utf8Path);
    const fs::path dir = wanted.parent_path();
    const fs::path stem = wanted.stem();
    const fs::path ext = wanted.extension();

    for (int i = 1; i < 10000; ++i) {
        fs::path candidate = wanted;
        if (i > 1) {
            fs::path name = stem;
            name += fs::u8path(" (" + std::to_string(i) + ")");
            name += ext;
            candidate = dir / name;
        }
        const int fd = openExclusive(candidate);
        if (fd < 0) {
            if (errno == EEXIST) continue; // ya existe: probar el siguiente nombre
            throw Error(ErrorCode::WriteFailed, "cannot create " + candidate.u8string());
        }
        const bool ok = writeAll(fd, data);
        const bool closed = closeFd(fd) == 0;
        if (!ok || !closed) {
            // El archivo lo acabamos de crear nosotros: se puede borrar sin riesgo.
            std::error_code ec;
            fs::remove(candidate, ec);
            throw Error(ErrorCode::WriteFailed, "cannot write " + candidate.u8string());
        }
        return candidate.u8string();
    }
    throw Error(ErrorCode::WriteFailed, "too many files named " + utf8Path);
}

} // namespace juyadocscan
