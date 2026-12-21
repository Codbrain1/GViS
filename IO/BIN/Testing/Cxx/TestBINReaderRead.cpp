#include "Common/Enums/IOEnums.h"
#include "Common/Structures/FileSchemeStructures.h"
#include "IO/BIN/BINReader.h"
#include <QDataStream>
#include <QFile>
#include <QTemporaryDir>
#include <QtEndian>
#include <QtTest>

using namespace GViS::IO;

class TestBINReaderRead : public QObject {
    Q_OBJECT

  private slots:
    void read_data() {
        QTest::addColumn<int>("particleCount");
        QTest::addColumn<bool>("interleaved");
        QTest::addColumn<FieldType>("attributeType");
        QTest::addColumn<FieldType>("coordinateType");
        QTest::addColumn<FilePolicy>("policy");

        const auto addCases = [](const char* prefix, FieldType attributeType,
                                 FieldType coordinateType) {
            QTest::newRow(prefix) << 100 << true << attributeType << coordinateType
                                  << FilePolicy::ForceStandart;
        };

        addCases("double-double-stream", FieldType::Float64, FieldType::Float64);
        addCases("float-double-stream", FieldType::Float32, FieldType::Float64);
        addCases("int-double-stream", FieldType::Int32, FieldType::Float64);
        addCases("double-float-stream", FieldType::Float64, FieldType::Float32);
        addCases("float-float-stream", FieldType::Float32, FieldType::Float32);
        addCases("int-float-stream", FieldType::Int32, FieldType::Float32);

        QTest::newRow("double-double-mmap") << 100 << true << FieldType::Float64
                                            << FieldType::Float64 << FilePolicy::ForceMapped;
        QTest::newRow("double-double-columnar") << 100 << false << FieldType::Float64
                                                << FieldType::Float64
                                                << FilePolicy::ForceStandart;
        QTest::newRow("float-float-columnar") << 100 << false << FieldType::Float32
                                              << FieldType::Float32
                                              << FilePolicy::ForceMapped;
        QTest::newRow("int-double-columnar") << 100 << false << FieldType::Int32
                                             << FieldType::Float64
                                             << FilePolicy::ForceStandart;
    }

    void read() {
        QFETCH(int, particleCount);
        QFETCH(bool, interleaved);
        QFETCH(FieldType, attributeType);
        QFETCH(FieldType, coordinateType);
        QFETCH(FilePolicy, policy);

        const QString path = createTestFile(particleCount, interleaved, attributeType,
                                            coordinateType);
        QVERIFY(!path.isEmpty());

        BINReader reader;
        reader.setPolicy(policy);
        const auto result = reader.read(path, createScheme(interleaved, attributeType,
                                                           coordinateType));

        QVERIFY2(result.data != nullptr, "Reader returned no dataset");
        const auto& particles = result.data->particleData();
        QCOMPARE(particles.particleCount(), static_cast<std::size_t>(particleCount));
        QCOMPARE(positionComponent(particles, particleCount / 2, 0),
                 static_cast<double>(particleCount / 2));
        QCOMPARE(positionComponent(particles, particleCount / 2, 1),
                 static_cast<double>(particleCount));

        const auto* field = particles.getField("TestAttribute");
        QVERIFY(field != nullptr);
        const double expected = attributeType == FieldType::Int32
                                    ? static_cast<double>(particleCount / 2)
                                    : static_cast<double>(particleCount / 2) + 0.5;
        QCOMPARE(fieldValue(*field, particleCount / 2), expected);
        QFile::remove(path);
    }

    void rejectsIncompleteHeaderAndData() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const auto scheme = createScheme(true, FieldType::Float64, FieldType::Float64);
        BINReader reader;

        const QString headerPath = dir.filePath("header.bin");
        QFile header(headerPath);
        QVERIFY(header.open(QIODevice::WriteOnly));
        QDataStream headerStream(&header);
        headerStream.setByteOrder(QDataStream::LittleEndian);
        headerStream << qint32(1);
        header.close();
        const auto headerResult = reader.read(headerPath, scheme);
        QCOMPARE(headerResult.status, ReadStatus::InvalidFileStructure);
        QVERIFY(!headerResult.data);

        const QString dataPath = dir.filePath("data.bin");
        QFile data(dataPath);
        QVERIFY(data.open(QIODevice::WriteOnly));
        QDataStream dataStream(&data);
        dataStream.setByteOrder(QDataStream::LittleEndian);
        dataStream << qint32(1) << double(1.0) << double(42.0);
        data.close();
        const auto dataResult = reader.read(dataPath, scheme);
        QVERIFY(dataResult.status != ReadStatus::Succes);
        QVERIFY(!dataResult.data);
    }

    void rejectsInvalidSchemes() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        BINReader reader;
        const QString path = dir.filePath("scheme.bin");

        const auto invalidVariant = reader.read(path, ReadScheme{});
        QCOMPARE(invalidVariant.status, ReadStatus::InvalidFileStructure);
        QVERIFY(!invalidVariant.data);

        auto invalidColumn = std::get<ColumnScheme>(
            createScheme(true, FieldType::Float64, FieldType::Float64));
        invalidColumn.columnsPolicy[0].numberOfComponents = 0;
        const auto invalidResult = reader.read(path, invalidColumn);
        QCOMPARE(invalidResult.status, ReadStatus::InvalidFileStructure);
        QVERIFY(!invalidResult.data);
    }

    void readsMetadataWithoutCreatingDataSet() {
        const QString path = createTestFile(7, true, FieldType::Float64, FieldType::Float64);
        QVERIFY(!path.isEmpty());

        BINReader reader;
        const auto result = reader.readMetadata(
            path, createScheme(true, FieldType::Float64, FieldType::Float64));

        QVERIFY(result.isSuccess());
        QCOMPARE(result.path, path);
        QCOMPARE(result.pointCount, 7.0);
        QCOMPARE(result.format, FileFormat::BIN);
        QFile::remove(path);
    }

  private:
    template <typename T> static void writeRaw(QDataStream& out, T value) {
        const T littleEndian = qToLittleEndian(value);
        out.writeRawData(reinterpret_cast<const char*>(&littleEndian), sizeof(T));
    }

    template <typename TAttribute, typename TCoordinate>
    static void writeInterleaved(QDataStream& out, int count) {
        for (int i = 0; i < count; ++i) {
            writeRaw(out, static_cast<TCoordinate>(i));
            writeRaw(out, static_cast<TCoordinate>(2 * i));
            writeRaw(out, static_cast<TCoordinate>(3 * i));
            writeRaw(out, static_cast<TAttribute>(i) + static_cast<TAttribute>(0.5));
        }
    }

    template <typename TAttribute, typename TCoordinate>
    static void writeColumnar(QDataStream& out, int count) {
        for (int i = 0; i < count; ++i)
            writeRaw(out, static_cast<TCoordinate>(i));
        for (int i = 0; i < count; ++i)
            writeRaw(out, static_cast<TCoordinate>(2 * i));
        for (int i = 0; i < count; ++i)
            writeRaw(out, static_cast<TCoordinate>(3 * i));
        for (int i = 0; i < count; ++i)
            writeRaw(out, static_cast<TAttribute>(i) + static_cast<TAttribute>(0.5));
    }

    static QString createTestFile(int count, bool interleaved, FieldType attributeType,
                                  FieldType coordinateType) {
        const QString path = "testData_tmp.bin";
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            return {};

        QDataStream out(&file);
        out.setByteOrder(QDataStream::LittleEndian);
        out << count << 1.25;

        const auto write = [&](auto attribute, auto coordinate) {
            if (interleaved)
                writeInterleaved<decltype(attribute), decltype(coordinate)>(out, count);
            else
                writeColumnar<decltype(attribute), decltype(coordinate)>(out, count);
        };

        if (attributeType == FieldType::Float64 && coordinateType == FieldType::Float64)
            write(double{}, double{});
        else if (attributeType == FieldType::Float32 && coordinateType == FieldType::Float64)
            write(float{}, double{});
        else if (attributeType == FieldType::Int32 && coordinateType == FieldType::Float64)
            write(int{}, double{});
        else if (attributeType == FieldType::Float64 && coordinateType == FieldType::Float32)
            write(double{}, float{});
        else if (attributeType == FieldType::Float32 && coordinateType == FieldType::Float32)
            write(float{}, float{});
        else
            write(int{}, float{});

        file.close();
        return path;
    }

    static ReadScheme createScheme(bool interleaved, FieldType attributeType,
                                   FieldType coordinateType) {
        ColumnScheme scheme;
        scheme.isInterleaved = interleaved;
        scheme.columnsPolicy.append(
            {coordinateType, -1, 3, true, "Coordinates"});
        scheme.columnsPolicy.append(
            {attributeType, -1, 1, false, "TestAttribute"});
        return scheme;
    }

    static double positionComponent(const ParticleData& particles, std::size_t index,
                                    std::size_t component) {
        return std::visit(
            [index, component](const auto& values) {
                return static_cast<double>(values.at(index).at(component));
            },
            particles.getPositions());
    }

    static double fieldValue(const ParticleData::FieldData& field, std::size_t index) {
        return std::visit(
            [index](const auto& values) { return static_cast<double>(values.at(index)); }, field);
    }
};

QTEST_MAIN(TestBINReaderRead)
#include "TestBINReaderRead.moc"
