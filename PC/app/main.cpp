/**
 * @file main.cpp
 * @brief Punto de entrada: modo línea de órdenes (solo núcleo) o interfaz GTK.
 *
 * Sin argumentos de orden (o solo con imágenes) abre la interfaz. Las órdenes
 * --version, --help, --list-filters y -o/--output usan únicamente el núcleo.
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <glib.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include "app.h"
#include "juyadocscancore/core.h"
#include "version.h"

namespace {

void printVersion()
{
    std::printf("%s %s\n", JUYADOCSCAN_NAME, JUYADOCSCAN_VERSION);
    std::printf("Copyright (c) %s %s (%s). MIT License.\n", JUYADOCSCAN_YEAR, JUYADOCSCAN_AUTHOR, JUYADOCSCAN_ORG);
}

void printHelp()
{
    std::printf(
        "%s %s - %s\n\n"
        "Usage:\n"
        "  juyadocscan [image...]                  Open the graphical interface\n"
        "  juyadocscan -o OUT.pdf [options] image...  Convert without interface\n\n"
        "Options:\n"
        "  -o, --output FILE   Output PDF (never overwritten: \" (2)\" is added if it exists)\n"
        "  --page SIZE         a4, letter or auto (image size / dpi); default a4\n"
        "  --filter ID         Filter for every page (see --list-filters)\n"
        "  --quality N         JPEG quality 30..100 (default 85)\n"
        "  --dpi N             Maximum image resolution 100..600 (default 200)\n"
        "  --no-detect         Use the whole image instead of detecting the document\n"
        "  --list-filters      List the available filters\n"
        "  -v, --version       Show the version\n"
        "  -h, --help          Show this help\n",
        JUYADOCSCAN_NAME, JUYADOCSCAN_VERSION, JUYADOCSCAN_DESCRIPTION);
}

/// Conversión sin interfaz. Devuelve el código de salida del proceso.
int runConvert(const std::string& output, const std::vector<std::string>& images, juyadocscan::PdfOptions opt,
               const std::string& filter, bool detect)
{
    if (images.empty()) {
        std::fprintf(stderr, "juyadocscan: no input images\n");
        return 2;
    }
    if (juyadocscan::FilterRegistry::find(filter) == nullptr) {
        std::fprintf(stderr, "juyadocscan: unknown filter '%s'\n", filter.c_str());
        return 2;
    }
    try {
        std::vector<juyadocscan::FileJob> jobs;
        for (const auto& path : images) {
            juyadocscan::FileJob job;
            job.path = path;
            job.edit.filterId = filter;
            if (detect) {
                // La detección trabaja sobre una copia reducida: basta una lectura a media resolución.
                job.edit.quad = juyadocscan::detectDocument(juyadocscan::loadPreview(path, 512, 1024));
            }
            jobs.push_back(std::move(job));
        }
        juyadocscan::PdfBuilder builder;
        juyadocscan::addFilesParallel(builder, jobs, opt);
        const std::string written = juyadocscan::writeNewFile(output, builder.build(opt));
        std::printf("%s\n", written.c_str());
        return 0;
    } catch (const juyadocscan::Error& e) {
        std::fprintf(stderr, "juyadocscan: %s: %s\n", juyadocscan::errorKey(e.code()), e.what());
    } catch (const std::exception& e) {
        std::fprintf(stderr, "juyadocscan: %s\n", e.what());
    }
    return 1;
}

bool isCommandLineMode(const std::vector<std::string>& args)
{
    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        if (a == "-o" || a == "--output" || a == "--list-filters" || a == "-v" || a == "--version" ||
            a == "-h" || a == "--help")
            return true;
    }
    return false;
}

} // namespace

int main(int argc, char** argv)
{
#ifdef _WIN32
    // Argumentos en UTF-8 (argv de Windows usa la página de códigos local).
    char** utf8Argv = g_win32_get_command_line();
    std::vector<std::string> args;
    for (char** a = utf8Argv; a != nullptr && *a != nullptr; ++a) args.emplace_back(*a);
    g_strfreev(utf8Argv);
    (void)argc;
    (void)argv;
#else
    std::vector<std::string> args(argv, argv + argc);
#endif

    juyadocscan::initCore();

    if (!isCommandLineMode(args)) {
        std::vector<std::string> files(args.begin() + (args.empty() ? 0 : 1), args.end());
        return juyadocscan::gui::run(files);
    }

#ifdef _WIN32
    // Programa con subsistema gráfico: para escribir en la consola hay que conectarse a ella.
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        std::freopen("CONOUT$", "w", stdout);
        std::freopen("CONOUT$", "w", stderr);
    }
#endif

    std::string output;
    std::string filter = juyadocscan::FilterRegistry::defaultId();
    bool detect = true;
    juyadocscan::PdfOptions opt;
    opt.producer = std::string(JUYADOCSCAN_NAME) + " " + JUYADOCSCAN_VERSION;
    std::vector<std::string> images;

    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        auto value = [&](const char* name) -> std::string {
            if (i + 1 >= args.size()) {
                std::fprintf(stderr, "juyadocscan: %s needs a value\n", name);
                std::exit(2);
            }
            return args[++i];
        };
        if (a == "-v" || a == "--version") { printVersion(); return 0; }
        if (a == "-h" || a == "--help") { printHelp(); return 0; }
        if (a == "--list-filters") {
            for (const auto* f : juyadocscan::FilterRegistry::list()) std::printf("%s\n", f->id());
            return 0;
        }
        if (a == "-o" || a == "--output") output = value("--output");
        else if (a == "--page") opt.pageSize = juyadocscan::pageSizeFromId(value("--page"));
        else if (a == "--filter") filter = value("--filter");
        else if (a == "--quality") opt.jpegQuality = std::atoi(value("--quality").c_str());
        else if (a == "--dpi") opt.dpi = std::atoi(value("--dpi").c_str());
        else if (a == "--no-detect") detect = false;
        else if (!a.empty() && a[0] == '-') {
            std::fprintf(stderr, "juyadocscan: unknown option %s\n", a.c_str());
            return 2;
        } else images.push_back(a);
    }
    if (output.empty()) {
        std::fprintf(stderr, "juyadocscan: missing --output\n");
        return 2;
    }
    return runConvert(output, images, opt, filter, detect);
}
