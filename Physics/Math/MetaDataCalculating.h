#pragma once
#include "Common/Structures/DataSet.h"
#include "Common/Structures/DataNodeMetaData.h"
#include <memory>

namespace GViS::Physics::Math {
GViS::Core::DataNodeMetaData calculateMetaData(const std::shared_ptr<GViS::IO::DataSet>& dataSet,
                                               double timestamp);
double                       calculateTimestamp(double timestamp);
} // namespace GViS::Physics::Math