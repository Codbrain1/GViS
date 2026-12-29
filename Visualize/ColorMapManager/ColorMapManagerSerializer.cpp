#include "ColorMapManagerSerializer.h"
#include "Common/Structures/SessionStructures.h"
#include <algorithm>
#include <iterator>

namespace GViS::Visualize {

GViS::Session::ColorMapManagerDTO ColorMapManagerSerializer::toDTO() {
    GViS::Session::ColorMapManagerDTO dto;
    const auto maps = GViS::Visualize::ColorMapManager::instance().getAllMaps();
    std::copy_if(maps.cbegin(), maps.cend(), std::back_inserter(dto.colorMaps), [](const auto& map) {
        return !map.isPreset;
    });
    return dto;
}

void ColorMapManagerSerializer::fromDTO(const GViS::Session::ColorMapManagerDTO& dto) {
    for (const auto map : dto.colorMaps) {
        if (!map.isPreset)
            GViS::Visualize::ColorMapManager::instance().AddCustomMap(map);
    }
}

} // namespace GViS::Visualize