/**
 * @file filter.h
 * @brief Filtros de imagen como módulos que se registran solos.
 *
 * Añadir un filtro = añadir un archivo en core/modules/ con una clase derivada de
 * juyadocscan::Filter y la macro JUYADOCSCAN_REGISTER_FILTER. No hay que tocar la interfaz
 * ni CMake: la interfaz lista los filtros con FilterRegistry::list() y muestra el
 * nombre traducido con la clave "filter.<id>".
 *
 * @note El núcleo se compila como biblioteca OBJECT para que el enlazador no descarte
 *       los módulos (en una biblioteca estática se perderían los registros).
 */
#ifndef JUYADOCSCANCORE_FILTER_H
#define JUYADOCSCANCORE_FILTER_H

#include <memory>
#include <string>
#include <vector>

#include <opencv2/core.hpp>

namespace juyadocscan {

/// Filtro que se aplica a la página ya enderezada.
class Filter
{
  public:
    virtual ~Filter() = default;

    /// Identificador estable (se guarda en ajustes y se usa en la línea de órdenes).
    virtual const char* id() const = 0;

    /// Posición en los menús (menor = antes).
    virtual int order() const = 0;

    /**
     * @brief Aplica el filtro.
     * @param img Imagen BGR de 8 bits. El filtro puede devolverla en BGR o en gris
     *            (1 canal); el PDF usa DeviceRGB o DeviceGray según el resultado.
     */
    virtual void apply(cv::Mat& img) const = 0;
};

/// Registro global de filtros.
class FilterRegistry
{
  public:
    /// Registra un filtro (lo llaman las macros de los módulos al iniciar el programa).
    static void add(std::unique_ptr<Filter> filter);

    /// Filtros ordenados por Filter::order().
    static std::vector<const Filter*> list();

    /// Busca un filtro por identificador; nullptr si no existe.
    static const Filter* find(const std::string& id);

    /// Identificador del filtro por defecto ("original").
    static const char* defaultId() noexcept { return "original"; }
};

namespace detail {
/// Ayuda para registrar un filtro desde un objeto estático.
template <class T> struct FilterRegistrar
{
    FilterRegistrar() { FilterRegistry::add(std::make_unique<T>()); }
};
} // namespace detail

} // namespace juyadocscan

/// Registra la clase @p CLASS como filtro al iniciar el programa.
#define JUYADOCSCAN_REGISTER_FILTER(CLASS) \
    static const ::juyadocscan::detail::FilterRegistrar<CLASS> juyadocscan_registrar_##CLASS

#endif // JUYADOCSCANCORE_FILTER_H
