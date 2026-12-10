# JuyaDocScan para PC (Windows con MSYS2 UCRT64 y Linux).
#
#   Linux:   cmake -S . -B build && cmake --build build -j
#   Windows: cmake -S . -B build -G Ninja && cmake --build build
#
# La versión del proyecto se define SOLO aquí. De aquí salen --version, "Acerca de",
# las propiedades del .exe y el instalador.
cmake_minimum_required(VERSION 3.16)
project(JuyaDocScan VERSION 0.0.2 LANGUAGES CXX)

set(JUYADOCSCAN_EXE juyadocscan)
set(JUYADOCSCAN_DESCRIPTION "Document photos to PDF")
set(JUYADOCSCAN_AUTHOR "Carlos N. Perez-Montenegro")
set(JUYADOCSCAN_ORG "DonatellaTech")
set(JUYADOCSCAN_YEAR 2026)
set(JUYADOCSCAN_WEBSITE "https://donatellatech.com/JuyaDocScan")

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de compilación" FORCE)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
include(GNUInstallDirs)

# Ejecutable en build/bin y datos en build/share/juyadocscan: la misma estructura que la
# instalación, así el programa se ejecuta directamente desde la carpeta de compilación.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(JUYADOCSCAN_BUILD_DATADIR ${CMAKE_BINARY_DIR}/share/juyadocscan)

# --- Dependencias -----------------------------------------------------------------
find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK3 REQUIRED IMPORTED_TARGET gtk+-3.0)
find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs)
find_package(qpdf CONFIG QUIET)
if(TARGET qpdf::libqpdf)
    set(JUYADOCSCAN_QPDF_LIBS qpdf::libqpdf)
else()
    pkg_check_modules(QPDF REQUIRED IMPORTED_TARGET libqpdf)
    set(JUYADOCSCAN_QPDF_LIBS PkgConfig::QPDF)
endif()
set(JUYADOCSCAN_OPENCV_LIBS opencv_core opencv_imgproc opencv_imgcodecs)
# OpenCV 5 (p. ej. MSYS2) movió la geometría 2D al módulo "geometry"; OpenCV 4 (Debian) no lo tiene.
if(OpenCV_VERSION_MAJOR GREATER_EQUAL 5)
    find_package(OpenCV REQUIRED COMPONENTS core imgproc imgcodecs geometry)
    list(APPEND JUYADOCSCAN_OPENCV_LIBS opencv_geometry)
endif()

# --- Núcleo compartido (../core) ----------------------------------------------------
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../core ${CMAKE_BINARY_DIR}/core)

# --- Versión ------------------------------------------------------------------------
configure_file(app/version.h.in ${CMAKE_BINARY_DIR}/generated/version.h @ONLY)

# --- Interfaz (libjuyadocscangui): sin lógica de negocio ---------------------------------
file(GLOB JUYADOCSCAN_GUI_SOURCES CONFIGURE_DEPENDS gui/*.cpp)
add_library(juyadocscangui STATIC ${JUYADOCSCAN_GUI_SOURCES})
target_include_directories(juyadocscangui PUBLIC gui ${CMAKE_BINARY_DIR}/generated)
target_link_libraries(juyadocscangui PUBLIC juyadocscancore PkgConfig::GTK3)
target_compile_definitions(juyadocscangui PRIVATE
    JUYADOCSCAN_DATADIR="${CMAKE_INSTALL_FULL_DATADIR}/juyadocscan")

# --- Programa -----------------------------------------------------------------------
set(JUYADOCSCAN_APP_SOURCES app/main.cpp)
if(WIN32)
    configure_file(app/juyadocscan.rc.in ${CMAKE_BINARY_DIR}/generated/juyadocscan.rc @ONLY)
    list(APPEND JUYADOCSCAN_APP_SOURCES ${CMAKE_BINARY_DIR}/generated/juyadocscan.rc)
endif()
add_executable(${JUYADOCSCAN_EXE} WIN32 ${JUYADOCSCAN_APP_SOURCES})
target_link_libraries(${JUYADOCSCAN_EXE} PRIVATE juyadocscancore juyadocscangui)
target_include_directories(${JUYADOCSCAN_EXE} PRIVATE ${CMAKE_BINARY_DIR}/generated)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(juyadocscangui PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(${JUYADOCSCAN_EXE} PRIVATE -Wall -Wextra -Wpedantic)
endif()

# --- Recursos copiados a build/share/juyadocscan --------------------------------------------
foreach(dir config lang assets)
    file(GLOB_RECURSE files CONFIGURE_DEPENDS RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} ${dir}/*)
    foreach(f ${files})
        configure_file(${f} ${JUYADOCSCAN_BUILD_DATADIR}/${f} COPYONLY)
    endforeach()
endforeach()

# --- Instalación (Linux y CPack) ------------------------------------------------------
install(TARGETS ${JUYADOCSCAN_EXE} RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY config lang assets DESTINATION ${CMAKE_INSTALL_DATADIR}/juyadocscan)
install(FILES ../LICENSE ../THIRD_PARTY_NOTICES.md DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/juyadocscan)
if(UNIX AND NOT APPLE)
    install(FILES linux/com.donatellatech.JuyaDocScan.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES assets/juyadocscan.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
            RENAME com.donatellatech.JuyaDocScan.svg)
    install(FILES linux/com.donatellatech.JuyaDocScan.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
endif()

# Windows: DLL, iconos, esquemas y licencias que reúne empaquetar_windows.sh.
set(JUYADOCSCAN_WINDOWS_RUNTIME "" CACHE PATH "Carpeta con el entorno de ejecución de GTK para el instalador")
if(WIN32 AND JUYADOCSCAN_WINDOWS_RUNTIME AND IS_DIRECTORY "${JUYADOCSCAN_WINDOWS_RUNTIME}")
    install(DIRECTORY ${JUYADOCSCAN_WINDOWS_RUNTIME}/ DESTINATION .)
endif()

# --- Instalador de Windows (NSIS a través de CPack) --------------------------------------
set(CPACK_PACKAGE_NAME "JuyaDocScan")
set(CPACK_PACKAGE_VENDOR "${JUYADOCSCAN_ORG}")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "${JUYADOCSCAN_DESCRIPTION}")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "${JUYADOCSCAN_ORG}\\\\JuyaDocScan")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/../LICENSE")
set(CPACK_PACKAGE_FILE_NAME "JuyaDocScan-${PROJECT_VERSION}-win64")
set(CPACK_GENERATOR NSIS)
set(CPACK_NSIS_DISPLAY_NAME "JuyaDocScan")
set(CPACK_NSIS_URL_INFO_ABOUT "${JUYADOCSCAN_WEBSITE}")
set(CPACK_NSIS_HELP_LINK "${JUYADOCSCAN_WEBSITE}")
set(CPACK_NSIS_CONTACT "contacto@donatellatech.com")
set(CPACK_NSIS_PACKAGE_NAME "JuyaDocScan")
set(CPACK_NSIS_MUI_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/juyadocscan.ico")
set(CPACK_NSIS_MUI_UNIICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/juyadocscan.ico")
set(CPACK_NSIS_INSTALLED_ICON_NAME "bin\\\\juyadocscan.exe")
set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
set(CPACK_NSIS_MODIFY_PATH OFF)
set(CPACK_PACKAGE_EXECUTABLES "juyadocscan" "JuyaDocScan")
set(CPACK_CREATE_DESKTOP_LINKS "juyadocscan")
include(CPack)

# --- Documentación del código (Doxygen, opcional) ---------------------------------------
find_package(Doxygen QUIET)
if(DOXYGEN_FOUND)
    get_filename_component(JUYADOCSCAN_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/.. ABSOLUTE)
    configure_file(${JUYADOCSCAN_ROOT}/Doxyfile.in ${CMAKE_BINARY_DIR}/Doxyfile @ONLY)
    add_custom_target(docs COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_BINARY_DIR}/Doxyfile
                      COMMENT "Generando la documentación con Doxygen")
endif()
