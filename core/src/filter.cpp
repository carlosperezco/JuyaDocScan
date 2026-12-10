/**
 * @file filter.cpp
 * @brief Registro de filtros.
 */
#include "juyadocscancore/filter.h"

#include <algorithm>

namespace juyadocscan {

namespace {
/// Almacén del registro. Variable local estática: existe antes de que los módulos
/// se registren, sea cual sea el orden de inicialización de los archivos.
std::vector<std::unique_ptr<Filter>>& storage()
{
    static std::vector<std::unique_ptr<Filter>> filters;
    return filters;
}
} // namespace

void FilterRegistry::add(std::unique_ptr<Filter> filter)
{
    auto& s = storage();
    s.push_back(std::move(filter));
    std::stable_sort(s.begin(), s.end(), [](const auto& a, const auto& b) {
        return a->order() < b->order();
    });
}

std::vector<const Filter*> FilterRegistry::list()
{
    std::vector<const Filter*> out;
    for (const auto& f : storage()) out.push_back(f.get());
    return out;
}

const Filter* FilterRegistry::find(const std::string& id)
{
    for (const auto& f : storage())
        if (id == f->id()) return f.get();
    return nullptr;
}

} // namespace juyadocscan
