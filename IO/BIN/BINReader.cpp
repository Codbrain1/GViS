#include "BINReader.h"
#include "Common/Logger/Logger.h"
#include <QDataStream>
#include <QFileInfo>
#include <algorithm>
#include <limits>
#include <variant>

namespace GViS::IO {
BINReader::~BINReader() = default;

ReadResult BINReader::read(const QString& path, const ReadScheme& scheme) const {
    if (!path.endsWith(".bin", Qt::CaseInsensitive))
        return {nullptr,
                path,
                "BinReader requires .bin file format: " + path,
                0.0,
                0.0,
                FileFormat::BIN,
                scheme,
                ReadStatus::InvalidFormat};

    QFile file(path);
    if (!validate(file, scheme))
        return {nullptr,
                path,
                "Unsupported file structure: " + path,
                0.0,
                0.0,
                FileFormat::BIN,
                scheme,
                ReadStatus::InvalidFileStructure};

    if (!file.open(QIODevice::ReadOnly))
        return {nullptr,
                path,
                "Could not open file: " + path,
                0.0,
                0.0,
                FileFormat::BIN,
                scheme,
                ReadStatus::FileNotFound};

    const auto& config = std::get<ColumnScheme>(scheme);
    if (config.headerOffsetBytes > 0 && !file.seek(config.headerOffsetBytes))
        return {nullptr,
                path,
                "Could not read file header: " + path,
                0.0,
                0.0,
                FileFormat::BIN,
                scheme,
                ReadStatus::InvalidFileStructure};

    const auto metadata = readHeader(file, path, scheme);
    if (!metadata.isSuccess())
        return {nullptr,
                metadata.path,
                metadata.errMessage,
                metadata.timestamp,
                metadata.pointCount,
                metadata.format,
                metadata.scheme,
                metadata.status};

    const int N            = static_cast<int>(metadata.pointCount);
    size_t    particleSize = 0;
    for (const auto& column : config.columnsPolicy) {
        size_t typeSize = 0;
        switch (column.dataType) {
            case FieldType::Float64:
                typeSize = sizeof(double);
                break;
            case FieldType::Float32:
                typeSize = sizeof(float);
                break;
            case FieldType::Int32:
                typeSize = sizeof(int);
                break;
            default:
                return {nullptr,
                        path,
                        "Unsupported column type: " + column.name,
                        0.0,
                        0.0,
                        FileFormat::BIN,
                        scheme,
                        ReadStatus::InvalidFileStructure};
        }
        particleSize += typeSize * static_cast<size_t>(column.numberOfComponents);
    }

    const qint64 dataStart = config.headerOffsetBytes + sizeof(int) + sizeof(double);
    ReadContext  context{std::vector<ParticleData::Vec3d>(static_cast<size_t>(N)),
                         {},
                         config,
                         N,
                         dataStart,
                         particleSize};
    if (!prepareData(context))
        return {nullptr,
                path,
                "Could not create DataSet fields: " + path,
                0.0,
                0.0,
                FileFormat::BIN,
                scheme,
                ReadStatus::InvalidFileStructure};

    const qint64 expectedDataSize = static_cast<qint64>(N) * particleSize;
    if (file.size() - context.dataStartPos != expectedDataSize)
        return {nullptr,
                path,
                "Error file size: " + path,
                0.0,
                0.0,
                FileFormat::BIN,
                scheme,
                ReadStatus::InvalidFileStructure};

    bool useMap  = m_policy == FilePolicy::ForceMapped ||
                   (m_policy == FilePolicy::Auto && file.size() >= 100 * 1024 * 1024);
    bool success = false;
    if (useMap) {
        success = readMmap(file, context, expectedDataSize);
        if (!success) {
            qCWarning(LogIO) << "Mapping failed; falling back to standard read";
            if (!file.seek(context.dataStartPos))
                success = false;
            else
                success = readStream(file, context);
        }
    } else {
        success = readStream(file, context);
    }

    if (!success)
        return {nullptr,
                path,
                "Failed read file: " + path,
                0.0,
                0.0,
                FileFormat::BIN,
                scheme,
                ReadStatus::UnknownError};

    auto  data      = std::make_shared<DataSet>();
    auto& particles = data->particleData();
    if (!particles.setPositions(std::move(context.positions)))
        return {nullptr,
                path,
                "Could not set particle positions: " + path,
                0.0,
                0.0,
                FileFormat::BIN,
                scheme,
                ReadStatus::UnknownError};

    for (auto it = context.fields.cbegin(); it != context.fields.cend(); ++it) {
        if (!particles.addField(it.key(), it.value()))
            return {nullptr,
                    path,
                    "Could not add field: " + it.key(),
                    0.0,
                    0.0,
                    FileFormat::BIN,
                    scheme,
                    ReadStatus::UnknownError};
    }

    return {data,
            path,
            {},
            metadata.timestamp,
            metadata.pointCount,
            FileFormat::BIN,
            scheme,
            ReadStatus::Succes};
}

MetadataResult BINReader::readMetadata(const QString& path, const ReadScheme& scheme) const {
    if (!path.endsWith(".bin", Qt::CaseInsensitive))
        return {path,
                "BinReader requires .bin file format: " + path,
                0.0,
                0.0,
                FileFormat::BIN,
                scheme,
                ReadStatus::InvalidFormat};

    QFile file(path);
    if (!validate(file, scheme))
        return {path,
                "Unsupported file structure: " + path,
                0.0,
                0.0,
                FileFormat::BIN,
                scheme,
                ReadStatus::InvalidFileStructure};
    if (!file.open(QIODevice::ReadOnly))
        return {path,
                "Could not open file: " + path,
                0.0,
                0.0,
                FileFormat::BIN,
                scheme,
                ReadStatus::FileNotFound};

    const auto& config = std::get<ColumnScheme>(scheme);
    if (config.headerOffsetBytes > 0 && !file.seek(config.headerOffsetBytes))
        return {path,
                "Could not read file header: " + path,
                0.0,
                0.0,
                FileFormat::BIN,
                scheme,
                ReadStatus::InvalidFileStructure};
    return readHeader(file, path, scheme);
}

MetadataResult
BINReader::readHeader(QFile& file, const QString& path, const ReadScheme& scheme) const {
    QDataStream headerStream(&file);
    headerStream.setByteOrder(QDataStream::LittleEndian);
    headerStream.setFloatingPointPrecision(QDataStream::DoublePrecision);

    int    particleCount = 0;
    double timestamp     = 0.0;
    headerStream >> particleCount >> timestamp;
    if (headerStream.status() != QDataStream::Ok || particleCount <= 0)
        return {path,
                "Incorrect number of particles in file " + path,
                0.0,
                0.0,
                FileFormat::BIN,
                scheme,
                ReadStatus::InvalidFileStructure};

    return {path,
            {},
            timestamp,
            static_cast<double>(particleCount),
            FileFormat::BIN,
            scheme,
            ReadStatus::Succes};
}

bool BINReader::validate(const QFile& file, const ReadScheme& scheme) const {
    if (!std::holds_alternative<ColumnScheme>(scheme)) {
        qCCritical(LogIO) << "BinReader requires ColumnScheme; file:" << file.fileName();
        return false;
    }

    const auto& config         = std::get<ColumnScheme>(scheme);
    bool        hasCoordinates = false;
    for (const auto& column : config.columnsPolicy) {
        if (column.name.isEmpty() || column.numberOfComponents < 1)
            return false;
        if (column.isCoordinate) {
            if (hasCoordinates || column.numberOfComponents != 3)
                return false;
            hasCoordinates = true;
        } else if (column.numberOfComponents != 1) {
            qCCritical(LogIO) << "Only scalar fields are supported by DataSet:" << column.name;
            return false;
        }
        if (column.dataType != FieldType::Float64 && column.dataType != FieldType::Float32 &&
            column.dataType != FieldType::Int32)
            return false;
    }
    return hasCoordinates;
}

bool BINReader::prepareData(ReadContext& context) const {
    for (const auto& column : context.config.columnsPolicy) {
        if (column.isCoordinate)
            continue;
        if (context.fields.contains(column.name))
            return false;

        switch (column.dataType) {
            case FieldType::Float64:
                context.fields.insert(column.name, std::vector<double>(context.N));
                break;
            case FieldType::Float32:
                context.fields.insert(column.name, std::vector<float>(context.N));
                break;
            case FieldType::Int32:
                context.fields.insert(column.name, std::vector<int>(context.N));
                break;
            default:
                return false;
        }
    }
    return true;
}

double* BINReader::rawPoints(ReadContext& context) {
    auto& positions = std::get<std::vector<ParticleData::Vec3d>>(context.positions);
    return positions.empty() ? nullptr : positions.front().data();
}

void* BINReader::fieldData(ReadContext& context, const QString& name) {
    auto it = context.fields.find(name);
    if (it == context.fields.end())
        return nullptr;
    return std::visit([](auto& values) -> void* { return values.data(); }, it.value());
}

bool BINReader::readMmap(QFile& file, ReadContext& context, qint64 expectedDataSize) const {
    uchar* mappedData = file.map(context.dataStartPos, expectedDataSize);
    if (!mappedData)
        return false;

    double*    rawPointsPtr = rawPoints(context);
    const bool result       = context.config.isInterleaved
                                  ? readInterleavedMmap(mappedData, context, rawPointsPtr)
                                  : readNonInterleavedMmap(mappedData, context, rawPointsPtr);
    file.unmap(mappedData);
    return result;
}

bool BINReader::readInterleavedMmap(const uchar* startPtr,
                                    ReadContext& context,
                                    double*      rawPointsPtr) const {
    struct ColumnTarget {
        FieldType type;
        size_t offset;
        bool   coordinate;
        void*  data;
    };

    QList<ColumnTarget> targets;
    size_t              offset = 0;
    for (const auto& column : context.config.columnsPolicy) {
        const size_t typeSize = column.dataType == FieldType::Float64  ? sizeof(double)
                                : column.dataType == FieldType::Float32 ? sizeof(float)
                                                                  : sizeof(int);
        void*        data = column.isCoordinate ? rawPointsPtr : fieldData(context, column.name);
        if (!data)
            return false;
        targets.append({column.dataType, offset, column.isCoordinate, data});
        offset += typeSize * static_cast<size_t>(column.numberOfComponents);
    }

#pragma omp parallel for if (context.N >= 32768) schedule(static)
    for (int i = 0; i < context.N; ++i) {
        const uchar* particle = startPtr + static_cast<size_t>(i) * context.particleSize;
        for (const auto& target : targets) {
            const uchar* source = particle + target.offset;
            if (target.coordinate) {
                double* destination = static_cast<double*>(target.data) + i * 3;
                if (target.type == FieldType::Float64) {
                    const auto* values = reinterpret_cast<const double*>(source);
                    for (int c = 0; c < 3; ++c)
                        destination[c] = qFromLittleEndian(values[c]);
                } else {
                    const auto* values = reinterpret_cast<const float*>(source);
                    for (int c = 0; c < 3; ++c)
                        destination[c] = static_cast<double>(qFromLittleEndian(values[c]));
                }
            } else if (target.type == FieldType::Float64) {
                static_cast<double*>(target.data)[i] =
                    qFromLittleEndian(*reinterpret_cast<const double*>(source));
            } else if (target.type == FieldType::Float32) {
                static_cast<float*>(target.data)[i] =
                    qFromLittleEndian(*reinterpret_cast<const float*>(source));
            } else {
                static_cast<int*>(target.data)[i] =
                    qFromLittleEndian(*reinterpret_cast<const int*>(source));
            }
        }
    }
    return true;
}

bool BINReader::readNonInterleavedMmap(const uchar* startPtr,
                                       ReadContext& context,
                                       double*      rawPointsPtr) const {
    const uchar* current = startPtr;
    for (const auto& column : context.config.columnsPolicy) {
        const size_t typeSize = column.dataType == FieldType::Float64  ? sizeof(double)
                                : column.dataType == FieldType::Float32 ? sizeof(float)
                                                                  : sizeof(int);
        void*        data     = column.isCoordinate ? static_cast<void*>(rawPointsPtr)
                                                    : fieldData(context, column.name);
        if (!data || !readColumnMmap(current, context.N, column, rawPointsPtr, data))
            return false;
        current += static_cast<size_t>(context.N) * typeSize *
                   static_cast<size_t>(column.numberOfComponents);
    }
    return true;
}

bool BINReader::readColumnMmap(const uchar*         columnPtr,
                               int                  N,
                               const ColumnMapping& col,
                               double*              rawPointsPtr,
                               void*                attributeData) const {
    if (col.isCoordinate) {
        if (col.dataType == FieldType::Float64) {
            const auto* source = reinterpret_cast<const double*>(columnPtr);
            for (int c = 0; c < 3; ++c)
                for (int i = 0; i < N; ++i)
                    rawPointsPtr[i * 3 + c] = qFromLittleEndian(source[c * N + i]);
        } else {
            const auto* source = reinterpret_cast<const float*>(columnPtr);
            for (int c = 0; c < 3; ++c)
                for (int i = 0; i < N; ++i)
                    rawPointsPtr[i * 3 + c] =
                        static_cast<double>(qFromLittleEndian(source[c * N + i]));
        }
        return true;
    }

    if (col.dataType == FieldType::Float64) {
        auto*       destination = static_cast<double*>(attributeData);
        const auto* source      = reinterpret_cast<const double*>(columnPtr);
        for (int i = 0; i < N; ++i)
            destination[i] = qFromLittleEndian(source[i]);
    } else if (col.dataType == FieldType::Float32) {
        auto*       destination = static_cast<float*>(attributeData);
        const auto* source      = reinterpret_cast<const float*>(columnPtr);
        for (int i = 0; i < N; ++i)
            destination[i] = qFromLittleEndian(source[i]);
    } else if (col.dataType == FieldType::Int32) {
        auto*       destination = static_cast<int*>(attributeData);
        const auto* source      = reinterpret_cast<const int*>(columnPtr);
        for (int i = 0; i < N; ++i)
            destination[i] = qFromLittleEndian(source[i]);
    } else {
        return false;
    }
    return true;
}

bool BINReader::readStream(QFile& file, ReadContext& context) const {
    double* rawPointsPtr = rawPoints(context);
    return context.config.isInterleaved ? readInterleavedStream(file, context, rawPointsPtr)
                                        : readNonInterleavedStream(file, context, rawPointsPtr);
}

bool BINReader::readColumnStream(QFile&               file,
                                 int                  N,
                                 const ColumnMapping& col,
                                 double*              rawPointsPtr,
                                 void*                attributeData) const {
    constexpr int chunkSize = 1024 * 1024;
    QByteArray    buffer(chunkSize, 0);
    const size_t  typeSize      = col.dataType == FieldType::Float64  ? sizeof(double)
                                  : col.dataType == FieldType::Float32 ? sizeof(float)
                                                                 : sizeof(int);
    const int     chunkElements = static_cast<int>(chunkSize / typeSize);

    for (int component = 0; component < col.numberOfComponents; ++component) {
        size_t particlesRead = 0;
        while (particlesRead < static_cast<size_t>(N)) {
            const int count = static_cast<int>(
                std::min<size_t>(chunkElements, static_cast<size_t>(N) - particlesRead));
            const int bytes = count * static_cast<int>(typeSize);
            if (file.read(buffer.data(), bytes) != bytes)
                return false;

            const auto* source = reinterpret_cast<const uchar*>(buffer.constData());
            if (col.isCoordinate) {
                if (col.dataType == FieldType::Float64)
                    processCoordChunk<double>(source,
                                              rawPointsPtr,
                                              particlesRead,
                                              count,
                                              component);
                else if (col.dataType == FieldType::Float32)
                    processCoordChunk<float>(source, rawPointsPtr, particlesRead, count, component);
                else
                    return false;
            } else if (col.dataType == FieldType::Float64) {
                processAttribChunk<double>(source,
                                           static_cast<double*>(attributeData),
                                           particlesRead,
                                           count,
                                           component);
            } else if (col.dataType == FieldType::Float32) {
                processAttribChunk<float>(source,
                                          static_cast<float*>(attributeData),
                                          particlesRead,
                                          count,
                                          component);
            } else if (col.dataType == FieldType::Int32) {
                processAttribChunk<int>(source,
                                        static_cast<int*>(attributeData),
                                        particlesRead,
                                        count,
                                        component);
            } else {
                return false;
            }
            particlesRead += static_cast<size_t>(count);
        }
    }
    return true;
}

bool BINReader::readInterleavedStream(QFile&       file,
                                      ReadContext& context,
                                      double*      rawPointsPtr) const {
    struct ColumnTarget {
        FieldType type;
        size_t offset;
        bool   coordinate;
        void*  data;
    };

    QList<ColumnTarget> targets;
    size_t              offset = 0;
    for (const auto& column : context.config.columnsPolicy) {
        const size_t typeSize = column.dataType == FieldType::Float64  ? sizeof(double)
                                : column.dataType == FieldType::Float32 ? sizeof(float)
                                                                  : sizeof(int);
        void*        data = column.isCoordinate ? rawPointsPtr : fieldData(context, column.name);
        if (!data)
            return false;
        targets.append({column.dataType, offset, column.isCoordinate, data});
        offset += typeSize * static_cast<size_t>(column.numberOfComponents);
    }

    const size_t stride = context.particleSize;
    if (stride == 0 || stride > static_cast<size_t>(std::numeric_limits<int>::max()))
        return false;

    constexpr size_t bufferSize  = 4 * 1024 * 1024;
    const size_t     rowsPerRead = std::max<size_t>(1, bufferSize / stride);
    QByteArray       buffer(static_cast<qsizetype>(rowsPerRead * stride), Qt::Uninitialized);

    for (int firstRow = 0; firstRow < context.N;) {
        const int rowsToRead = static_cast<int>(
            std::min<size_t>(rowsPerRead, static_cast<size_t>(context.N - firstRow)));
        const qint64 bytes = static_cast<qint64>(rowsToRead) * static_cast<qint64>(stride);
        if (file.read(buffer.data(), bytes) != bytes)
            return false;

        const uchar* begin = reinterpret_cast<const uchar*>(buffer.constData());
        for (int row = 0; row < rowsToRead; ++row) {
            const int    index    = firstRow + row;
            const uchar* particle = begin + static_cast<size_t>(row) * stride;
            for (const auto& target : targets) {
                const uchar* source = particle + target.offset;
                if (target.coordinate) {
                    double* destination = static_cast<double*>(target.data) + index * 3;
                    if (target.type == FieldType::Float64) {
                        const auto* values = reinterpret_cast<const double*>(source);
                        for (int c = 0; c < 3; ++c)
                            destination[c] = qFromLittleEndian(values[c]);
                    } else {
                        const auto* values = reinterpret_cast<const float*>(source);
                        for (int c = 0; c < 3; ++c)
                            destination[c] = static_cast<double>(qFromLittleEndian(values[c]));
                    }
                } else if (target.type == FieldType::Float64) {
                    static_cast<double*>(target.data)[index] =
                        qFromLittleEndian(*reinterpret_cast<const double*>(source));
                } else if (target.type == FieldType::Float32) {
                    static_cast<float*>(target.data)[index] =
                        qFromLittleEndian(*reinterpret_cast<const float*>(source));
                } else {
                    static_cast<int*>(target.data)[index] =
                        qFromLittleEndian(*reinterpret_cast<const int*>(source));
                }
            }
        }
        firstRow += rowsToRead;
    }
    return true;
}

bool BINReader::readNonInterleavedStream(QFile&       file,
                                         ReadContext& context,
                                         double*      rawPointsPtr) const {
    for (const auto& column : context.config.columnsPolicy) {
        void* data = column.isCoordinate ? static_cast<void*>(rawPointsPtr)
                                         : fieldData(context, column.name);
        if (!data || !readColumnStream(file, context.N, column, rawPointsPtr, data))
            return false;
    }
    return true;
}
} // namespace GViS::IO
