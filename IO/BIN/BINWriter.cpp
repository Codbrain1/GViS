#include "BINWriter.h"
#include "Common/Logger/Logger.h"
#include <qdebug.h>
#include <qlogging.h>
#include <qloggingcategory.h>
#include <variant>

namespace GViS::IO {
bool BINWriter::write(const QString& path,
                      const std::shared_ptr<DataSet>& data,
                      const WriteScheme& scheme) {
    QFile file(path);
    auto  isValide = validate(file, scheme);
    if (!isValide) {
        return false;
    }
    if (!file.open(QIODevice::WriteOnly)) {
        qCCritical(LogIO) << "File is not open: " << file.fileName();
        return false;
    }
    Q_UNUSED(data);
    const auto config = std::get<ColumnScheme>(scheme);
    Q_UNUSED(config);
    return false;
}

bool BINWriter::validate(QFile& file, const WriteScheme& scheme) {
    if (!std::holds_alternative<ColumnScheme>(scheme)) {
        qCCritical(LogIO) << "BinWriter requires ColumnScheme! file: " << file.fileName();
        return false;
    }
    auto config = std::get<ColumnScheme>(scheme);
    for (const auto& col : config.columnsPolicy) {
        if (col.dataType != FieldType::Float64 && col.dataType != FieldType::Float32 &&
            col.dataType != FieldType::Int32) {
            qCCritical(LogIO) << "Unsuported type in column: " << col.name;
            return false;
        }
        if (col.name.isEmpty()) {
            qCCritical(LogIO) << "Column name is empty!";
            return false;
        }
        if (col.numberOfComponents < 1) {
            qCCritical(LogIO) << "Number of Components can't less one!";
            return false;
        }
    }
    return true;
}
} // namespace GViS::IO