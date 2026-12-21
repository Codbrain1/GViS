#include "Common/Enums/IOEnums.h"
#include "Common/Structures/FileSchemeStructures.h"
#include "IO/BIN/BINReader.h"
#include <QDataStream>
#include <QFile>
#include <QTemporaryDir>
#include <QtEndian>
#include <QtTest>

using namespace GViS::IO;

class TestBINReaderFailures : public QObject {
    Q_OBJECT

  private slots:
    void rejectsNegativeParticleCount() {
        verifyRejected(makeFile("negative.bin", -1, true), validScheme());
    }

    void rejectsIncompleteHeader() {
        verifyRejected(makeFile("header.bin", 1, false, false), validScheme());
    }

    void rejectsShortPayload() {
        verifyRejected(makeFile("short.bin", 2, true, true, 1), validScheme());
    }

    void rejectsLongPayload() {
        verifyRejected(makeFile("long.bin", 1, true, true, 5), validScheme());
    }

    void rejectsWrongExtension() {
        QTemporaryDir dir;
        const QString path = dir.filePath("data.dat");
        makeFile(path, 1, true);
        BINReader reader;
        const auto result = reader.read(path, validScheme());
        QCOMPARE(result.status, ReadStatus::InvalidFormat);
        QVERIFY(!result.data);
    }

    void rejectsSchemeWithoutCoordinates() {
        verifyRejected(makeFile("no-coords.bin", 1, true), schemeWithoutCoordinates());
    }

    void rejectsSeveralCoordinateColumns() {
        auto scheme = std::get<ColumnScheme>(validScheme());
        scheme.columnsPolicy.append(
            {FieldType::Float32, -1, 3, true, "Coordinates2"});
        verifyRejected(makeFile("two-coords.bin", 1, true), scheme);
    }

    void rejectsUnsupportedType() {
        auto scheme = std::get<ColumnScheme>(validScheme());
        scheme.columnsPolicy[1].dataType = static_cast<FieldType>(99);
        verifyRejected(makeFile("type.bin", 1, true), scheme);
    }

    void rejectsEmptyAttributeName() {
        auto scheme = std::get<ColumnScheme>(validScheme());
        scheme.columnsPolicy[1].name.clear();
        verifyRejected(makeFile("name.bin", 1, true), scheme);
    }

    void rejectsZeroComponents() {
        auto scheme = std::get<ColumnScheme>(validScheme());
        scheme.columnsPolicy[1].numberOfComponents = 0;
        verifyRejected(makeFile("components.bin", 1, true), scheme);
    }

    void readsExactValuesAndMetadata_data() {
        QTest::addColumn<FieldType>("type");
        QTest::addColumn<bool>("interleaved");
        QTest::newRow("double-interleaved") << FieldType::Float64 << true;
        QTest::newRow("float-interleaved") << FieldType::Float32 << true;
        QTest::newRow("int-interleaved") << FieldType::Int32 << true;
        QTest::newRow("double-columnar") << FieldType::Float64 << false;
        QTest::newRow("float-columnar") << FieldType::Float32 << false;
        QTest::newRow("int-columnar") << FieldType::Int32 << false;
    }

    void readsExactValuesAndMetadata() {
        QFETCH(FieldType, type);
        QFETCH(bool, interleaved);
        QTemporaryDir dir;
        const QString path = makeFile(dir.filePath("values.bin"), 2, true, true, -1,
                                      interleaved, type);
        BINReader reader;
        const auto result = reader.read(path, schemeWithType(interleaved, type));
        QCOMPARE(result.status, ReadStatus::Succes);
        QCOMPARE(result.timestamp, 42.5);
        QCOMPARE(result.pointCount, 2.0);

        QVERIFY(result.data);
        const auto& particles = result.data->particleData();
        QCOMPARE(particles.particleCount(), std::size_t{2});
        QCOMPARE(positionComponent(particles, 1, 0), 10.0);
        QCOMPARE(positionComponent(particles, 1, 1), 20.0);
        QCOMPARE(positionComponent(particles, 1, 2), 30.0);

        const auto* values = particles.getField("Value");
        QVERIFY(values);
        QCOMPARE(fieldValue(*values, 1), 2.0);
    }

    void rejectsZeroSizeFileWhenForceMapped() {
        QTemporaryDir dir;
        const QString path = dir.filePath("empty.bin");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.close();
        BINReader reader;
        reader.setPolicy(FilePolicy::ForceMapped);
        const auto result = reader.read(path, validScheme());
        QCOMPARE(result.status, ReadStatus::InvalidFileStructure);
        QVERIFY(!result.data);
    }

    void mapsValidFileWhenForceMapped() {
        QTemporaryDir dir;
        const QString path = makeFile(dir.filePath("mapped.bin"), 1, true);
        BINReader reader;
        reader.setPolicy(FilePolicy::ForceMapped);
        const auto result = reader.read(path, validScheme());
        QCOMPARE(result.status, ReadStatus::Succes);
        QVERIFY(result.data);
    }

  private:
    static ReadScheme validScheme() {
        ColumnScheme scheme;
        scheme.isInterleaved = true;
        scheme.columnsPolicy.append(
            {FieldType::Float64, -1, 3, true, "Coordinates"});
        scheme.columnsPolicy.append(
            {FieldType::Float64, -1, 1, false, "Value"});
        return scheme;
    }

    static ReadScheme schemeWithoutCoordinates() {
        ColumnScheme scheme;
        scheme.columnsPolicy.append({FieldType::Float64, -1, 1, false, "Value"});
        return scheme;
    }

    static ReadScheme schemeWithType(bool interleaved, FieldType type) {
        ColumnScheme scheme;
        scheme.isInterleaved = interleaved;
        scheme.columnsPolicy.append(
            {FieldType::Float64, -1, 3, true, "Coordinates"});
        scheme.columnsPolicy.append({type, -1, 1, false, "Value"});
        return scheme;
    }

    template <typename T> static void writeRaw(QDataStream& out, T value) {
        const T littleEndian = qToLittleEndian(value);
        out.writeRawData(reinterpret_cast<const char*>(&littleEndian), sizeof(T));
    }

    static QString makeFile(const QString& path, int count, bool payload,
                            bool timestamp = true, int payloadCount = -1,
                            bool interleaved = true,
                            FieldType attributeType = FieldType::Float64) {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            return {};
        QDataStream out(&file);
        out.setByteOrder(QDataStream::LittleEndian);
        out << count;
        if (timestamp)
            out << 42.5;
        if (payload) {
            const int items = payloadCount < 0 ? count : payloadCount;
            const auto writeAttribute = [&](int i) {
                if (attributeType == FieldType::Int32)
                    writeRaw(out, i + 1);
                else if (attributeType == FieldType::Float32)
                    writeRaw(out, static_cast<float>(i + 1));
                else
                    writeRaw(out, static_cast<double>(i + 1));
            };
            if (interleaved) {
                for (int i = 0; i < items; ++i) {
                    writeRaw(out, static_cast<double>(i * 10));
                    writeRaw(out, static_cast<double>(i * 20));
                    writeRaw(out, static_cast<double>(i * 30));
                    writeAttribute(i);
                }
            } else {
                for (int component = 1; component <= 3; ++component)
                    for (int i = 0; i < items; ++i)
                        writeRaw(out, static_cast<double>(i * 10 * component));
                for (int i = 0; i < items; ++i)
                    writeAttribute(i);
            }
        }
        file.close();
        return path;
    }

    static void verifyRejected(const QString& path, const ReadScheme& scheme) {
        BINReader reader;
        const auto result = reader.read(path, scheme);
        QVERIFY(result.status != ReadStatus::Succes);
        QVERIFY(!result.data);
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

QTEST_APPLESS_MAIN(TestBINReaderFailures)
#include "TestBINReaderFailures.moc"
