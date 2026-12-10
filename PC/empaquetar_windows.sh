#!/usr/bin/env bash
# =====================================================================================
#  JuyaDocScan — empaquetado para Windows (terminal MSYS2 UCRT64)
# =====================================================================================
#
#  Paquetes necesarios (una sola vez):
#    pacman -S --needed mingw-w64-ucrt-x86_64-{toolchain,cmake,ninja,gtk3,opencv,qpdf,nsis} \
#                       mingw-w64-ucrt-x86_64-adwaita-icon-theme
#
#  Uso:
#    ./empaquetar_windows.sh               -> dist/ con el programa listo para ejecutar
#    ./empaquetar_windows.sh --instalador  -> además, instalador NSIS en instalador/
#    ./empaquetar_windows.sh --fuentes     -> además, código fuente de las bibliotecas
#                                             incluidas en fuentes_terceros/ (publíquelo
#                                             junto al instalador; lo pide la LGPL)
#    ./empaquetar_windows.sh --instalador --fuentes
#                                          -> todo lo que se publica en un release:
#                                             instalador/JuyaDocScan-X.Y.Z-win64.exe,
#                                             instalador/JuyaDocScan-X.Y.Z-third-party-sources.tar
#                                             e instalador/SHA256SUMS.txt
#
#  dist/ sigue la estructura que GTK espera:
#    bin/        juyadocscan.exe y todas sus DLL (detectadas con objdump)
#    lib/        cargadores de imágenes de gdk-pixbuf
#    share/      datos de JuyaDocScan, iconos de Adwaita y esquemas de GLib
#    licenses/   licencias y avisos de cada paquete incluido, paquetes.txt (paquete,
#                versión, licencia) y FUENTES.txt (dónde está el código fuente de cada uno)
# =====================================================================================
set -euo pipefail

cd "$(dirname "$0")"
[ "${MSYSTEM:-}" = "UCRT64" ] || { echo "Ejecute este script desde la terminal MSYS2 UCRT64." >&2; exit 1; }

INSTALADOR=0
FUENTES=0
for arg in "$@"; do
    case "$arg" in
        --instalador) INSTALADOR=1 ;;
        --fuentes) FUENTES=1 ;;
        *) echo "Opción desconocida: $arg" >&2; exit 1 ;;
    esac
done

PREFIX=/ucrt64

# --- Herramientas necesarias (y el paquete de pacman que las trae) ----------------------
FALTAN=()
need() { # orden paquete
    command -v "$1" >/dev/null 2>&1 || FALTAN+=("$1  ->  pacman -S --needed $2")
}
need cmake mingw-w64-ucrt-x86_64-cmake
need ninja mingw-w64-ucrt-x86_64-ninja
need objdump mingw-w64-ucrt-x86_64-binutils
need pacman pacman
need cygpath msys2-runtime
need gdk-pixbuf-query-loaders mingw-w64-ucrt-x86_64-gdk-pixbuf2
need glib-compile-schemas mingw-w64-ucrt-x86_64-glib2
[ "$INSTALADOR" = 1 ] && need makensis mingw-w64-ucrt-x86_64-nsis
[ "$INSTALADOR" = 1 ] && need cpack mingw-w64-ucrt-x86_64-cmake
# Descargadores, en orden: curl de MSYS (certificados de pacman), curl de UCRT64 y el
# curl.exe de Windows (usa el almacén de certificados de Windows, útil si un antivirus o
# proxy inspecciona HTTPS). Todos verifican el certificado.
CURLS=()
for c in /usr/bin/curl "$PREFIX/bin/curl" /c/Windows/System32/curl.exe; do
    [ -x "$c" ] && CURLS+=("$c")
done
[ "$FUENTES" = 1 ] && [ ${#CURLS[@]} -eq 0 ] && FALTAN+=("curl  ->  pacman -S --needed curl")
[ "$INSTALADOR" = 1 ] && need sha256sum coreutils
[ "$INSTALADOR" = 1 ] && [ "$FUENTES" = 1 ] && need tar tar
[ -d "$PREFIX/share/icons/Adwaita" ] || FALTAN+=("iconos Adwaita  ->  pacman -S --needed mingw-w64-ucrt-x86_64-adwaita-icon-theme")
if [ ${#FALTAN[@]} -gt 0 ]; then
    echo "Faltan herramientas. Instálelas y vuelva a ejecutar el script:" >&2
    printf '   %s\n' "${FALTAN[@]}" >&2
    exit 1
fi

BUILD=build
DIST=dist
RUNTIME="$BUILD/runtime" # lo que CPack añade al instalador además de lo instalado por CMake

echo ">> Compilando"
# JUYADOCSCAN_WINDOWS_RUNTIME vacío: build/runtime se rehace más abajo y solo se añade al
# instalador al final (si quedó guardado de una ejecución anterior, el install fallaría).
cmake -S . -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DJUYADOCSCAN_WINDOWS_RUNTIME=
cmake --build "$BUILD"

echo ">> Preparando $DIST/"
rm -rf "$DIST" "$RUNTIME"
cmake --install "$BUILD" --prefix "$DIST"
mkdir -p "$RUNTIME/bin" "$RUNTIME/lib" "$RUNTIME/share" "$RUNTIME/licenses"

# --- DLL: todas las que necesita el ejecutable y los cargadores, solo de /ucrt64 ---------
# Recorre las importaciones de cada binario con objdump (de binutils) y copia,
# recursivamente, las DLL que existen en $PREFIX/bin. Las DLL de Windows no están ahí y
# no se copian.
copy_dlls() {
    local pending=("$@") f dll
    while [ ${#pending[@]} -gt 0 ]; do
        f="${pending[0]}"
        pending=("${pending[@]:1}")
        while read -r dll; do
            [ -n "$dll" ] || continue
            [ -f "$RUNTIME/bin/$dll" ] && continue
            if [ -f "$PREFIX/bin/$dll" ]; then
                cp "$PREFIX/bin/$dll" "$RUNTIME/bin/"
                pending+=("$RUNTIME/bin/$dll")
            fi
        done < <(objdump -p "$f" | sed -n 's/^[[:space:]]*DLL Name: //p' | tr -d '\r')
    done
}

# Cargadores de gdk-pixbuf (PNG, JPEG...) para los iconos y el logotipo.
PIXBUF_DIR="lib/gdk-pixbuf-2.0/2.10.0"
mkdir -p "$RUNTIME/$PIXBUF_DIR/loaders"
cp "$PREFIX/$PIXBUF_DIR/loaders/"*.dll "$RUNTIME/$PIXBUF_DIR/loaders/" 2>/dev/null || true
# Ayudante de GLib para el diálogo de archivos y abrir enlaces.
cp "$PREFIX/bin/gdbus.exe" "$RUNTIME/bin/" 2>/dev/null || true
GDBUS=()
[ -f "$RUNTIME/bin/gdbus.exe" ] && GDBUS=("$RUNTIME/bin/gdbus.exe")
copy_dlls "$BUILD/bin/juyadocscan.exe" "$RUNTIME/$PIXBUF_DIR/loaders/"*.dll "${GDBUS[@]}"
# loaders.cache con rutas relativas a la carpeta de instalación (gdk-pixbuf las resuelve
# desde la carpeta padre de bin/). Sin esto GTK no puede cargar iconos y se cierra al abrir.
# gdk-pixbuf-query-loaders escribe la ruta tal como se le da ("build/runtime/lib/..."):
# se le quita el prefijo "build/runtime/".
GDK_PIXBUF_MODULEDIR="$RUNTIME/$PIXBUF_DIR/loaders" gdk-pixbuf-query-loaders \
    | sed -e "s|\"$RUNTIME/|\"|" -e "s|= $RUNTIME/|= |" > "$RUNTIME/$PIXBUF_DIR/loaders.cache"
# Solo se revisan las líneas de módulo (terminan en .dll"); otras, como la firma de XPM
# ("/* XPM */"), también empiezan por comillas y barra.
if grep -q '^"\([A-Za-z]:\|/\|build/\)[^"]*\.dll"' "$RUNTIME/$PIXBUF_DIR/loaders.cache" \
   || ! grep -q "^\"$PIXBUF_DIR/loaders/libpixbufloader-png.dll\"" "$RUNTIME/$PIXBUF_DIR/loaders.cache"; then
    echo "Error: loaders.cache no tiene rutas relativas válidas:" >&2
    grep '^"' "$RUNTIME/$PIXBUF_DIR/loaders.cache" | head -3 >&2
    exit 1
fi

# Esquemas de GLib (diálogos de archivos) e iconos.
mkdir -p "$RUNTIME/share/glib-2.0/schemas"
cp "$PREFIX/share/glib-2.0/schemas/"*.xml "$RUNTIME/share/glib-2.0/schemas/"
glib-compile-schemas "$RUNTIME/share/glib-2.0/schemas"
mkdir -p "$RUNTIME/share/icons"
cp -r "$PREFIX/share/icons/Adwaita" "$RUNTIME/share/icons/"
cp -r "$PREFIX/share/icons/hicolor" "$RUNTIME/share/icons/" 2>/dev/null || true
gtk-update-icon-cache -q -f "$RUNTIME/share/icons/Adwaita" 2>/dev/null || true

# --- Licencias: paquete dueño de cada archivo copiado, su versión y su licencia ---------
# Se revisan las DLL/EXE y también los datos copiados (iconos de Adwaita y hicolor,
# esquemas de GLib), que tienen licencia propia (Adwaita: CC BY-SA 3.0 / LGPL 3).
LIST="$RUNTIME/licenses/paquetes.txt"
SOURCES_LIST="$RUNTIME/licenses/FUENTES.txt"
AVISOS=()
{
    find "$RUNTIME/bin" "$RUNTIME/lib" \( -name '*.dll' -o -name '*.exe' \) | while read -r f; do
        pacman -Qoq "$PREFIX/${f#$RUNTIME/}" 2>/dev/null || true
    done
    for f in "$RUNTIME/share/glib-2.0/schemas/"*.xml; do pacman -Qoq "$PREFIX/${f#$RUNTIME/}" 2>/dev/null || true; done
    pacman -Qoq "$PREFIX/share/icons/Adwaita/index.theme" 2>/dev/null || true
    pacman -Qoq "$PREFIX/share/icons/hicolor/index.theme" 2>/dev/null || true
} | sort -u > "$RUNTIME/licenses/.paquetes"

echo "# Paquetes MSYS2 incluidos: paquete versión | licencia | proyecto original" > "$LIST"
cat > "$SOURCES_LIST" <<'TXT'
Código fuente de las bibliotecas incluidas / Source code of the bundled libraries
================================================================================
Las bibliotecas LGPL (GTK, GLib, Cairo, Pango, GdkPixbuf...) se usan sin modificar y como
DLL separadas: puede reemplazarlas por otras versiones compatibles. Su código fuente exacto
(el paquete fuente de MSYS2 con el código original y las recetas de compilación) está en:
The LGPL libraries are used unmodified, as separate DLLs that can be replaced. Their exact
source code (MSYS2 source package: upstream source plus build recipe) is available at:

TXT
while read -r pkg; do
    ver="$(pacman -Q "$pkg" | awk '{print $2}')"
    lic="$(pacman -Qi "$pkg" | sed -n 's/^Licenses *: //p')"
    url="$(pacman -Qi "$pkg" | sed -n 's/^URL *: //p')"
    base="$(sed -n '/^%BASE%$/{n;p;q}' "/var/lib/pacman/local/$pkg-$ver/desc" 2>/dev/null || true)"
    [ -n "$base" ] || base="mingw-w64-${pkg#mingw-w64-ucrt-x86_64-}"
    src="https://mirror.msys2.org/mingw/sources/$base-$ver.src.tar.zst"
    echo "$pkg $ver | $lic | $url" >> "$LIST"
    echo "$pkg $ver: $src" >> "$SOURCES_LIST"

    # Textos de licencia: carpeta share/licenses del paquete y cualquier archivo de
    # licencia/aviso que el paquete instale (LICENSE, COPYING, NOTICE, README.ijg...).
    dest="$RUNTIME/licenses/$pkg"
    for d in "$PREFIX/share/licenses/${pkg#mingw-w64-ucrt-x86_64-}" "$PREFIX/share/licenses/$pkg"; do
        [ -d "$d" ] && { mkdir -p "$dest"; cp -r "$d/." "$dest/"; }
    done
    pacman -Qlq "$pkg" | grep -Ei '/(licen[cs]e|copying|notice|copyright|readme\.ijg)[^/]*$' \
        | while read -r f; do [ -f "$f" ] && { mkdir -p "$dest"; cp -u "$f" "$dest/"; }; done || true
    [ -d "$dest" ] || AVISOS+=("$pkg: no instala ningún archivo de licencia; añada el texto a mano ($lic).")
    # GPL sin excepción ni alternativa obligaría a publicar todo bajo GPL: avisar.
    if echo "$lic" | grep -Eq '(^|[^L])GPL' && ! echo "$lic" | grep -Eqi 'LGPL|exception| OR '; then
        AVISOS+=("$pkg: licencia $lic (GPL). Revise antes de distribuir.")
    fi
done < "$RUNTIME/licenses/.paquetes"
rm -f "$RUNTIME/licenses/.paquetes"
# Apache 2.0 pide incluir el archivo NOTICE del proyecto si existe (qpdf lo tiene).
grep -q qpdf "$LIST" && ! ls "$RUNTIME/licenses/"*qpdf*/NOTICE* >/dev/null 2>&1 \
    && AVISOS+=("qpdf: falta NOTICE.md (Apache 2.0 lo exige). Descárguelo de https://github.com/qpdf/qpdf/blob/v$(pacman -Q mingw-w64-ucrt-x86_64-qpdf | awk "{print \$2}" | cut -d- -f1)/NOTICE.md a licenses/ y vuelva a empaquetar.")
cp ../LICENSE "$RUNTIME/licenses/JuyaDocScan-LICENSE.txt"
cp ../THIRD_PARTY_NOTICES.md "$RUNTIME/licenses/"

# Fuentes de terceros (opcional, recomendado al publicar el instalador: la LGPL pide dar
# acceso al código fuente de las bibliotecas desde el mismo sitio que el binario).
if [ "$FUENTES" = 1 ]; then
    echo ">> Descargando el código fuente de los paquetes incluidos a fuentes_terceros/"
    mkdir -p fuentes_terceros
    FALLOS=0
    while read -r u; do
        f="fuentes_terceros/$(basename "$u")"
        [ -s "$f" ] && continue
        echo "   $(basename "$u")"
        OK=0
        for c in "${CURLS[@]}"; do
            if "$c" -fsSL --retry 3 -o "$f.part" "$u"; then OK=1; break; fi
        done
        if [ "$OK" = 0 ]; then
            echo "   No se pudo descargar $u" >&2
            rm -f "$f.part" 2>/dev/null || true
            FALLOS=$((FALLOS + 1))
            continue
        fi
        mv "$f.part" "$f"
    done < <(grep -o 'https://mirror[^ ]*' "$SOURCES_LIST")
    if [ "$FALLOS" -gt 0 ]; then
        echo "Error: no se pudieron descargar $FALLOS paquetes fuente (probado con: ${CURLS[*]}). Revise la conexión y vuelva a ejecutar (lo ya descargado se conserva)." >&2
        echo "Si el error es de certificado: pacman -S --needed ca-certificates mingw-w64-ucrt-x86_64-ca-certificates && update-ca-trust" >&2
        exit 1
    fi
    echo ">> Fuentes en fuentes_terceros/ ($(ls fuentes_terceros | wc -l) archivos)"
fi

cp -r "$RUNTIME/." "$DIST/"
echo ">> Revise $LIST antes de publicar."
if [ ${#AVISOS[@]} -gt 0 ]; then
    echo ">> AVISOS DE LICENCIA:"
    printf '   - %s\n' "${AVISOS[@]}"
fi
echo ">> Programa listo: $DIST/bin/juyadocscan.exe"

if [ "$INSTALADOR" = 1 ]; then
    echo ">> Creando el instalador (NSIS)"
    # CMake vuelve a leer build/runtime (ver install(DIRECTORY ... OPTIONAL) en CMakeLists.txt).
    cmake -S . -B "$BUILD" -DJUYADOCSCAN_WINDOWS_RUNTIME="$(cygpath -m "$PWD/$RUNTIME")"
    (cd "$BUILD" && cpack -G NSIS)
    mkdir -p instalador
    mv "$BUILD"/JuyaDocScan-*-win64.exe instalador/
    VERSION="$(sed -n 's/^project(JuyaDocScan VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)"
    PUBLICAR=("JuyaDocScan-$VERSION-win64.exe")
    if [ "$FUENTES" = 1 ]; then
        # Los paquetes fuente ya vienen comprimidos (.tar.zst): basta un .tar que los agrupe.
        echo ">> Agrupando las fuentes de terceros"
        tar -cf "instalador/JuyaDocScan-$VERSION-third-party-sources.tar" -C fuentes_terceros .
        PUBLICAR+=("JuyaDocScan-$VERSION-third-party-sources.tar")
    else
        echo ">> AVISO: sin --fuentes no se genera el archivo de fuentes de terceros, necesario al publicar." >&2
    fi
    (cd instalador && sha256sum "${PUBLICAR[@]}" > SHA256SUMS.txt)
    echo ">> Archivos para publicar en instalador/:"
    printf '   %s\n' "${PUBLICAR[@]}" SHA256SUMS.txt
fi
