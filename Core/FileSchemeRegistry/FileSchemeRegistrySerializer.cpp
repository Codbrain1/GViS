#include "FileSchemeRegistrySerializer.h"
#include "Common/Structures/SessionStructures.h"
#include "FileSchemeRegistry.h"
#include <QSet>

namespace GViS::Session {

FileSchemeRegistryDTO FileSchemeRegistrySerializer::toDTO(Core::FileSchemeRegistry* registry) {
    FileSchemeRegistryDTO dto;
    if (registry) {
        dto.readSchemes  = registry->allReadSchemes();
        dto.writeSchemes = registry->allWriteSchemes();
    }
    return dto;
}

bool FileSchemeRegistrySerializer::fromDTO(const FileSchemeRegistryDTO& dto,
                                           Core::FileSchemeRegistry*    registry) {
    if (!registry)
        return false;

    const auto hasUniqueIds = [](const auto& schemes) {
        QSet<QUuid> ids;
        for (const auto& scheme : schemes) {
            if (scheme.id.isNull() || ids.contains(scheme.id))
                return false;
            ids.insert(scheme.id);
        }
        return true;
    };

    if (!hasUniqueIds(dto.readSchemes) || !hasUniqueIds(dto.writeSchemes))
        return false;

    registry->clear();

    for (const auto& scheme : dto.readSchemes) {
        if (!registry->registerReadScheme(scheme))
            return false;
    }
    for (const auto& scheme : dto.writeSchemes) {
        if (!registry->registerWriteScheme(scheme))
            return false;
    }

    return true;
}
} // namespace GViS::Session