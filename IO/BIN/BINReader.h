#pragma once

#include "Common/Enums/IOEnums.h"
#include "Common/Interfaces/IReader.h"
#include "Common/Structures/DataSet.h"
#include "Common/Structures/FileSchemeStructures.h"
#include "../ReadResult.h"
#include <QFile>
#include <QtEndian>
#include <cstddef>
#include <memory>

namespace GViS::IO {
class BINReader : public IReader {
  public:
    ~BINReader() override;

    void setPolicy(FilePolicy policy) override {
        m_policy = policy;
    }

    ReadResult read(const QString& path, const ReadScheme& scheme) const override;
    MetadataResult readMetadata(const QString& path, const ReadScheme& scheme) const override;

  private:
    struct ReadContext {
        ParticleData::PositionsVariant positions = std::vector<ParticleData::Vec3d>{};
        QHash<QString, ParticleData::FieldData> fields;
        const ColumnScheme& config;
        int                 N;
        qint64              dataStartPos;
        size_t              particleSize;
    };

    FilePolicy m_policy = FilePolicy::Auto;

    bool prepareData(ReadContext& context) const;
    bool readStream(QFile& file, ReadContext& context) const;
    bool readMmap(QFile& file, ReadContext& context, qint64 expectedDataSize) const;

    bool readInterleavedMmap(const uchar* startPtr,
                             ReadContext&  context,
                             double*       rawPointsPtr) const;
    bool readNonInterleavedMmap(const uchar* startPtr,
                                ReadContext&  context,
                                double*       rawPointsPtr) const;
    bool readInterleavedStream(QFile& file, ReadContext& context, double* rawPointsPtr) const;
    bool readNonInterleavedStream(QFile& file, ReadContext& context, double* rawPointsPtr) const;

    bool readColumnMmap(const uchar*         columnPtr,
                        int                  N,
                        const ColumnMapping& col,
                        double*              rawPointsPtr,
                        void*                attributeData) const;
    bool readColumnStream(QFile&               file,
                          int                  N,
                          const ColumnMapping& col,
                          double*              rawPointsPtr,
                          void*                attributeData) const;

    template <class T>
    static void processCoordChunk(const uchar* srcBuffer,
                                  double*      rawPointsPtr,
                                  size_t       indParticle,
                                  size_t       count,
                                  int          indComp);

    template <class TSrc, class TDst>
    static void processAttribChunk(const uchar* srcBuffer,
                                   TDst*        attribArray,
                                   size_t       indParticle,
                                   size_t       count,
                                   int          indComp);

    static double* rawPoints(ReadContext& context);
    static void* fieldData(ReadContext& context, const QString& name);
    bool validate(const QFile& file, const ReadScheme& scheme) const;
    MetadataResult readHeader(QFile& file, const QString& path, const ReadScheme& scheme) const;
};

template <class T>
void BINReader::processCoordChunk(const uchar* srcBuffer,
                                  double*      rawPointsPtr,
                                  size_t       indParticle,
                                  size_t       count,
                                  int          indComp) {
    if (indComp >= 3)
        return;

    const T* src = reinterpret_cast<const T*>(srcBuffer);
    double*  dst = rawPointsPtr + (indParticle * 3) + indComp;
    for (size_t i = 0; i < count; ++i) {
        *dst = static_cast<double>(qFromLittleEndian(src[i]));
        dst += 3;
    }
}

template <class TSrc, class TDst>
void BINReader::processAttribChunk(const uchar* srcBuffer,
                                   TDst*        attribArray,
                                   size_t       indParticle,
                                   size_t       count,
                                   int          indComp) {
    const TSrc* src = reinterpret_cast<const TSrc*>(srcBuffer);
    TDst*       dst = attribArray + indParticle;
    for (size_t i = 0; i < count; ++i) {
        *dst = static_cast<TDst>(qFromLittleEndian(src[i]));
        ++dst;
    }
}
} // namespace GViS::IO
