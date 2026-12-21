#include "MetaDataCalculating.h"
#include <algorithm>
#include <limits>

namespace GViS::Physics::Math {
GViS::Core::DataNodeMetaData calculateMetaData(
    const std::shared_ptr<GViS::IO::DataSet>& dataSet, double timestamp) {
    GViS::Core::DataNodeMetaData stats;
    stats.timestamp = timestamp;
    stats.cellCount = 0;
    stats.pointCount = 0;
    std::fill(std::begin(stats.bounds), std::end(stats.bounds), 0.0);

    if (dataSet) {
        const auto& particles = dataSet->particleData();
        stats.pointCount = static_cast<qint64>(particles.particleCount());

        if (stats.pointCount > 0) {
            std::fill(std::begin(stats.bounds), std::end(stats.bounds),
                      std::numeric_limits<double>::max());
            stats.bounds[1] = stats.bounds[3] = stats.bounds[5] =
                std::numeric_limits<double>::lowest();

            std::visit(
                [&stats](const auto& positions) {
                    for (const auto& position : positions) {
                        stats.bounds[0] = std::min(stats.bounds[0], static_cast<double>(position[0]));
                        stats.bounds[1] = std::max(stats.bounds[1], static_cast<double>(position[0]));
                        stats.bounds[2] = std::min(stats.bounds[2], static_cast<double>(position[1]));
                        stats.bounds[3] = std::max(stats.bounds[3], static_cast<double>(position[1]));
                        if (position.size() == 3) {
                            stats.bounds[4] =
                                std::min(stats.bounds[4], static_cast<double>(position[2]));
                            stats.bounds[5] =
                                std::max(stats.bounds[5], static_cast<double>(position[2]));
                        } else {
                            stats.bounds[4] = 0.0;
                            stats.bounds[5] = 0.0;
                        }
                    }
                },
                particles.getPositions());

            stats.center[0] = (stats.bounds[0] + stats.bounds[1]) / 2.0;
            stats.center[1] = (stats.bounds[2] + stats.bounds[3]) / 2.0;
            stats.center[2] = (stats.bounds[4] + stats.bounds[5]) / 2.0;
        }

        for (const auto& fieldName : particles.getFields()) {
            const auto* field = particles.getField(fieldName);
            if (!field)
                continue;

            const auto range = std::visit(
                [](const auto& values) -> QPair<double, double> {
                    if (values.empty())
                        return {0.0, 0.0};
                    const auto [minIt, maxIt] = std::minmax_element(values.cbegin(), values.cend());
                    return {static_cast<double>(*minIt), static_cast<double>(*maxIt)};
                },
                *field);
            stats.scalarRanges.insert(fieldName, range);
        }
    }
    return stats;
}

double calculateTimestamp(double timestamp) {
    double Km  = 3.72;
    double Kr  = 0.9;
    double l_v = 65.76 * sqrt(Km / Kr); // km/s
    double l_r = 10 * Kr;               // kpc
    double l_t = l_r / l_v * 1000.0 * 0.9784;
    return timestamp * l_t;
}
} // namespace GViS::Physics::Math