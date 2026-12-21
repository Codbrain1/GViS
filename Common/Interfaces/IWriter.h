#pragma once
#include "Common/Enums/IOEnums.h"
#include "Common/Structures/FileSchemeStructures.h"
#include "Logger/Logger.h"
#include "IO/ReadResult.h"
#include <QString>
#include <qcontainerfwd.h>
#include <qlogging.h>
#include <qtypes.h>

namespace GViS
{
class IWriter
{
public:
  virtual ~IWriter() = default;
  virtual void setPolicy(IO::FilePolicy policy) = 0;
  virtual bool write(const QString& path,
                     const std::shared_ptr<IO::DataSet>& data,
                     const IO::WriteScheme& scheme) = 0;
};
} // namespace GViS