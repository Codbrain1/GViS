#pragma once
#include "Common/Enums/IOEnums.h"
#include "Common/Structures/FileSchemeStructures.h"
#include "IO/ReadResult.h"
#include <QString>

namespace GViS
{
class IReader
{
public:
  virtual ~IReader() = default;
  virtual void setPolicy(IO::FilePolicy policy) = 0;
  virtual IO::ReadResult read(const QString &path, const IO::ReadScheme &scheme) const = 0;
  virtual IO::MetadataResult readMetadata(const QString& path, const IO::ReadScheme& scheme) const {
    return {path,
            "Metadata reading is not supported for this file format",
            0.0,
            0.0,
            IO::FileFormat::Unknown,
            scheme,
            IO::ReadStatus::InvalidFormat};
  }

};
} // namespace GViS