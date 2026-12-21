#pragma once
#include <QString>
#include <qcontainerfwd.h>
namespace GViS::IO
{
Q_NAMESPACE

enum class ReadStatus
{
  Succes,
  FileNotFound,
  InvalidFormat,
  InvalidFileStructure,
  UnknownError
};

enum class FilePolicy
{
  Auto,         // автоматическое определение способа чтения исходя из объемов данных
  ForceMapped,  // используется Qmap для проэцирования файлов в виртуальную память
  ForceStandart // обычное чтение через стандартные QFile
};

enum class FieldType
{
  Float64,
  Float32,
  Int32
};
Q_ENUM_NS(FieldType)

enum class FileFormat
{
  BIN,  // специфичный бинарный формат
  TXT,  // специфичный текстовый формат
  GRD,  // формат Surfer представляет собой реглярную стеку с значениями
  HDF5, // формат для больших данных, включает архивирование
  Unknown
};
Q_ENUM_NS(FileFormat)

// версия программы моделирования
enum class ModelingProgrammVersion
{
  V2,
  V2_3
};
Q_ENUM_NS(ModelingProgrammVersion)

// способ чтения данных (быстрое чтение только заголовка или чтение всего файла)
enum class ImportRole
{
  ProjectData, // загрузка только заголовка для отображения записи в UI
  FullData,    // загрузка всего файла
};

inline QString fileformatToString(FileFormat format)
{
  switch (format)
  {
  case GViS::IO::FileFormat::BIN:
    return "BIN";
  case GViS::IO::FileFormat::GRD:
    return "GRD";
  case GViS::IO::FileFormat::HDF5:
    return "HDF5";
  case GViS::IO::FileFormat::TXT:
    return "TXT";
  default:
    return "Unknown";
  }
}
inline FileFormat fileformatFromString(QString s)
{
  if (s == "BIN")
    return GViS::IO::FileFormat::BIN;
  if (s == "GRD")
    return GViS::IO::FileFormat::GRD;
  if (s == "HDF5")
    return GViS::IO::FileFormat::HDF5;
  if (s == "TXT")
    return GViS::IO::FileFormat::TXT;
  return FileFormat::Unknown;
}
} // namespace GViS::IO