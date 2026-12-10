# Núcleo de JuyaDocScan: lógica sin interfaz, compartida por todas sus interfaces.
#
# Se compila como biblioteca OBJECT: así todos los módulos (filtros) entran en el
# programa final y sus registros automáticos se ejecutan. En una biblioteca estática
# el enlazador descartaría los archivos que nadie referencia.
#
# Quien incluye este directorio debe haber encontrado antes OpenCV (core, imgproc,
# imgcodecs) y qpdf, y definir los objetivos importados OpenCV y qpdf::libqpdf,
# o las variables JUYADOCSCAN_OPENCV_LIBS / JUYADOCSCAN_QPDF_LIBS.
cmake_minimum_required(VERSION 3.16)

find_package(Threads REQUIRED)

file(GLOB JUYADOCSCAN_CORE_MODULES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/modules/*.cpp)

add_library(juyadocscancore OBJECT
    src/batch.cpp
    src/core.cpp
    src/error.cpp
    src/files.cpp
    src/filter.cpp
    src/geometry.cpp
    src/image.cpp
    src/pdf.cpp
    ${JUYADOCSCAN_CORE_MODULES})

target_compile_features(juyadocscancore PUBLIC cxx_std_17)
# qpdf 11: usar ya la API nueva de punteros (evita la advertencia de PointerHolder).
target_compile_definitions(juyadocscancore PRIVATE POINTERHOLDER_TRANSITION=4)
set_target_properties(juyadocscancore PROPERTIES CXX_EXTENSIONS OFF POSITION_INDEPENDENT_CODE ON)
target_include_directories(juyadocscancore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(juyadocscancore PUBLIC ${JUYADOCSCAN_OPENCV_LIBS} ${JUYADOCSCAN_QPDF_LIBS} Threads::Threads)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(juyadocscancore PRIVATE -Wall -Wextra -Wpedantic)
endif()
