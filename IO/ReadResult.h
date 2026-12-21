#pragma once
#include "Common/Enums/IOEnums.h"
#include "Common/Structures/FileSchemeStructures.h"
#include "Common/Structures/DataSet.h"
#include <memory>

namespace GViS::IO {
struct MetadataResult {
    QString        path;
    QString        errMessage;
    double         timestamp  = 0.0;
    double         pointCount = 0.0;
    IO::FileFormat format     = IO::FileFormat::Unknown;
    IO::ReadScheme scheme;
    ReadStatus     status = ReadStatus::UnknownError;

    bool isSuccess() const {
        return status == ReadStatus::Succes;
    }
};

struct ReadResult { // результат чтения одного файла
    std::shared_ptr<DataSet> data = nullptr;
    QString                  path;
    QString                  errMessage;
    double                   timestamp;
    double                   pointCount;
    IO::FileFormat           format;
    IO::ReadScheme           scheme;
    ReadStatus               status = ReadStatus::UnknownError;

    bool isSuccess() const {
        return status == ReadStatus::Succes && static_cast<bool>(data);
    }
};
} // namespace GViS::IO