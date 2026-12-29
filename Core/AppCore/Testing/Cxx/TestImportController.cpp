#include <QDataStream>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#include <algorithm>

#include "Common/Structures/ObjectRegistryStructures.h"
#include "Core/AppCore/ImportController.h"
#include "Core/DataManager/DataManager.h"
#include "Core/FileSchemeRegistry/FileSchemeRegistry.h"
#include "Core/ObjectRegistry/ObjectRegistry.h"
#include "Core/TaskManager/TaskManager.h"

using namespace GViS::Core;
using namespace GViS::Core::Controllers;

class TestImportController : public QObject {
    Q_OBJECT

  private slots:

    void init() {
        m_taskManager        = std::make_unique<TaskManager>();
        m_dataManager        = std::make_unique<DataManager>(m_taskManager.get());
        m_registry           = std::make_unique<ObjectRegistry>();
        m_fileSchemeRegistry = std::make_unique<FileSchemeRegistry>();
        m_fileSchemeRegistry->registerStandartPresets();
        m_controller = std::make_unique<ImportController>(m_dataManager.get(),
                                                          m_registry.get(),
                                                          m_fileSchemeRegistry.get());
        m_controller->initialize();
    }

    void testImportsPhysicalUnitsFromIniFile() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        const QString path = directory.filePath("parameters.ini");
        QFile         file(path);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
        file.write("4.25 ---- Km (x 10^10 Msun)\n"
                   "1.5 ---- Kr (x 10 kpc)\n"
                   "1.0 ---- Zcool\n");
        file.close();

        const auto result = m_controller->importIniFile(path);

        QVERIFY(result.has_value());
        QCOMPARE(result->Km, 4.25);
        QCOMPARE(result->Kr, 1.5);
        QVERIFY(!result->haveGamma);
    }

    void testRejectsInvalidPhysicalUnitsIniFile() {
        const auto missingResult = m_controller->importIniFile("missing.ini");
        QVERIFY(!missingResult.has_value());
        QCOMPARE(missingResult.error(), GViS::IO::ReadStatus::FileNotFound);

        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        const QString path = directory.filePath("parameters.ini");
        QFile         file(path);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Text));
        file.write("4.25 ---- Km\n0 ---- Kr\n");
        file.close();

        const auto invalidResult = m_controller->importIniFile(path);
        QVERIFY(!invalidResult.has_value());
        QCOMPARE(invalidResult.error(), GViS::IO::ReadStatus::InvalidFileStructure);
    }

    void testFindsNodeByFilePath() {
        auto node  = std::make_shared<DataNode>(nullptr, "Imported data");
        node->path = "data.bin";
        m_registry->registerNode(node);

        QCOMPARE(m_controller->getNodeIdByFilePath(node->path), std::optional<QUuid>(node->id));
        QVERIFY(!m_controller->getNodeIdByFilePath("missing.bin").has_value());
        QCOMPARE(m_controller->getNodeById(node->id), node);
    }

    void testFindsExperimentContainingNodePath() {
        auto node     = std::make_shared<DataNode>(nullptr, "Snapshot node");
        node->path    = "step_001.bin";
        auto snapshot = std::make_shared<Snapshot>("Step 1");
        snapshot->addComponent(node);
        auto experiment = std::make_shared<Experiment>("Experiment");
        experiment->addSnapshot(snapshot);
        m_registry->registerExperiment(experiment);
        m_registry->registerSnapshot(snapshot, experiment->id);
        m_registry->registerNodeToSnapshot(node, snapshot->id);

        QCOMPARE(m_controller->getExperimentIdByNodePath(node->path),
                 std::optional<QUuid>(experiment->id));
        QVERIFY(!m_controller->getExperimentIdByNodePath("missing.bin").has_value());
        QCOMPARE(m_registry->getAllExperiments().size(), 1);
    }

    void testCreatesExperimentFromValidRequest() {
        m_controller->importExperiment(QStringList{QStringLiteral("Gas.bin")},
                                       QStringLiteral("Imported experiment"));

        QCOMPARE(m_registry->experimentCount(), 1);
        QCOMPARE(m_registry->getAllExperiments().front()->name,
                 QStringLiteral("Imported experiment"));
    }

    void testRejectsInvalidExperimentRequests() {
        m_controller->importExperiment({}, QStringLiteral("Experiment"));
        m_controller->importExperiment(QStringList{QStringLiteral("Gas.bin")}, {});

        QCOMPARE(m_registry->experimentCount(), 0);
    }

    void testImportsSingleBinFileAsynchronously() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = createGasBin(directory.path() + "/Gas_single.bin", 1.25);

        QSignalSpy dirtySpy(m_controller.get(), &ImportController::markSessionDirty);
        m_controller->importFiles({path});

        QTRY_COMPARE(m_registry->nodeCount(), 1);
        QCOMPARE(dirtySpy.count(), 1);
        auto node = m_registry->getAllNodes().front();
        QCOMPARE(node->path, path);
        QCOMPARE(node->type, GViS::Visualize::EntityType::Gas);
        QVERIFY(node->data != nullptr);
    }

    void testDoesNotImportTheSameFileTwiceWhileFirstImportIsPending() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = createGasBin(directory.filePath("Gas_duplicate.bin"), 1.25);

        QSignalSpy finishedSpy(m_dataManager.get(), &DataManager::ioFinished);
        QSignalSpy startedSpy(m_dataManager.get(), &DataManager::ioStarted);
        QSignalSpy duplicateSpy(m_controller.get(), &ImportController::duplicateFileSkipped);
        m_controller->importFiles({path, directory.filePath("./Gas_duplicate.bin")});
        m_controller->importFiles({path});

        QCOMPARE(startedSpy.count(), 1);
        QCOMPARE(duplicateSpy.count(), 2);
        QTRY_COMPARE(finishedSpy.count(), 1);
        QTRY_COMPARE(m_registry->nodeCount(), 1);
        QCOMPARE(m_registry->getAllNodes().front()->path, path);
        m_controller->importFiles({directory.filePath("./Gas_duplicate.bin")});
        QCOMPARE(startedSpy.count(), 1);
        QCOMPARE(duplicateSpy.count(), 3);
    }

    void testReadsBatchMetadataWithoutImportingData() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = createGasBin(directory.filePath("Gas_metadata.bin"), 3.5);
        QVERIFY(!path.isEmpty());

        const GViS::IO::PresetKey key{GViS::Visualize::EntityType::Gas,
                                      GViS::IO::FileFormat::BIN,
                                      GViS::IO::ModelingProgrammVersion::V2};
        const auto schemeId = m_fileSchemeRegistry->findPresetId(key);
        QVERIFY(schemeId.has_value());
        const auto scheme = m_fileSchemeRegistry->getReadScheme(*schemeId);
        QVERIFY(scheme.has_value());

        QSignalSpy metadataSpy(m_dataManager.get(), &DataManager::metadataReady);
        QSignalSpy finishedSpy(m_dataManager.get(), &DataManager::ioFinished);
        m_dataManager->importBatchMetadataAsync({{path, *scheme}});

        QTRY_COMPARE(metadataSpy.count(), 1);
        QTRY_COMPARE(finishedSpy.count(), 1);
        QCOMPARE(finishedSpy.front().at(1).toBool(), true);
        QCOMPARE(m_registry->nodeCount(), 0);
    }

    void testPersistsV2_3SchemeIdForImportedGas() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = createGasV2_3Bin(directory.filePath("Gas_v2_3.bin"), 1.25);

        m_controller->importFiles({path}, GViS::IO::ModelingProgrammVersion::V2_3);

        QTRY_COMPARE(m_registry->nodeCount(), 1);
        const GViS::IO::PresetKey key{GViS::Visualize::EntityType::Gas,
                                      GViS::IO::FileFormat::BIN,
                                      GViS::IO::ModelingProgrammVersion::V2_3};
        const auto expectedSchemeId = m_fileSchemeRegistry->findPresetId(key);
        QVERIFY(expectedSchemeId.has_value());
        QCOMPARE(m_registry->getAllNodes().front()->scheme, *expectedSchemeId);
    }

    void testImportsPhysicalUnitsWhenLoadingExperimentDirectory() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        QVERIFY(!createGasBin(directory.filePath("Gas_001.bin"), 1.0).isEmpty());

        QFile iniFile(directory.filePath("parameters.ini"));
        QVERIFY(iniFile.open(QIODevice::WriteOnly | QIODevice::Text));
        iniFile.write("4.25 ---- Km\n1.5 ---- Kr\n");
        iniFile.close();

        m_controller->importExperiment(directory.path());

        QTRY_COMPARE(m_registry->experimentCount(), 1);
        const auto experiment = m_registry->getAllExperiments().front();
        QCOMPARE(experiment->profile.Km, 4.25);
        QCOMPARE(experiment->profile.Kr, 1.5);
        QVERIFY(!experiment->profile.haveGamma);
    }

    void testImportsBatchIntoGroupedExperimentSnapshots() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString first  = createGasBin(directory.path() + "/Gas_a.bin", 4.0);
        const QString second = createGasBin(directory.path() + "/Gas_b.bin", 4.0);

        m_controller->importExperiment({first, second}, QStringLiteral("Batch experiment"));

        QTRY_COMPARE(m_registry->nodeCount(), 2);
        QTRY_COMPARE(m_registry->snapshotCount(), 1);
        QCOMPARE(m_registry->experimentCount(), 1);
        const auto experiment = m_registry->getAllExperiments().front();
        QCOMPARE(experiment->name, QStringLiteral("Batch experiment"));
        QCOMPARE(experiment->snapshots.size(), 1);
        QCOMPARE(experiment->snapshots.front()->components.size(), 2);
    }

    void testLoadsOnlyFirstThirtyExperimentFilesByTimestamp() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());

        QStringList paths;
        for (int timestamp = 31; timestamp >= 0; --timestamp) {
            const QString path = createGasBin(
                directory.filePath(QString("Gas_%1.bin").arg(timestamp, 2, 10, QLatin1Char('0'))),
                static_cast<double>(timestamp));
            QVERIFY(!path.isEmpty());
            paths.append(path);
        }

        m_controller->importExperiment(paths, QStringLiteral("Lazy experiment"));

        QTRY_COMPARE(m_registry->nodeCount(), 32);
        const auto nodes = m_registry->getAllNodes();
        QTRY_VERIFY(std::count_if(nodes.cbegin(),
                                  nodes.cend(),
                                  [](const std::shared_ptr<DataNode>& node) {
                                      return node->data != nullptr;
                                  }) == 30);

        for (const auto& node : nodes) {
            const int timestamp = QFileInfo(node->path).baseName().right(2).toInt();
            QCOMPARE(node->isLoaded(), timestamp < 30);
        }
    }

    void testRejectsFailedSingleImportWithoutRegisteringNode() {
        QSignalSpy finishedSpy(m_dataManager.get(), &DataManager::ioFinished);
        m_controller->importFiles({QStringLiteral("Gas_missing.bin")});

        QTRY_COMPARE(finishedSpy.count(), 1);
        QCOMPARE(finishedSpy.front().front().toBool(), false);
        QCOMPARE(m_registry->nodeCount(), 0);
    }

    void testLazyLoadsNodeAndPreventsDuplicateRequests() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = createGasBin(directory.path() + "/Gas_lazy.bin", 2.5);
        auto          node = std::make_shared<DataNode>(nullptr, "Lazy node");
        node->path         = path;
        node->format       = GViS::IO::FileFormat::BIN;
        node->type         = GViS::Visualize::EntityType::Gas;
        m_registry->registerNode(node);

        QSignalSpy startedSpy(m_dataManager.get(), &DataManager::ioStarted);
        QSignalSpy loadedSpy(m_controller.get(), &ImportController::nodeDataLoaded);
        m_controller->onRequestDataLoad(node->id);
        m_controller->onRequestDataLoad(node->id);

        QCOMPARE(startedSpy.count(), 1);
        QTRY_COMPARE(loadedSpy.count(), 1);
        QCOMPARE(loadedSpy.front().front().value<QUuid>(), node->id);
        QVERIFY(node->data != nullptr);
    }

    void testLazyLoadFailureReleasesRequestLock() {
        auto node    = std::make_shared<DataNode>(nullptr, "Missing node");
        node->path   = QStringLiteral("Gas_missing.bin");
        node->format = GViS::IO::FileFormat::BIN;
        node->type   = GViS::Visualize::EntityType::Gas;
        m_registry->registerNode(node);

        QSignalSpy startedSpy(m_dataManager.get(), &DataManager::ioStarted);
        m_controller->onRequestDataLoad(node->id);
        QCOMPARE(startedSpy.count(), 1);
        const QUuid taskId = startedSpy.front().front().value<QUuid>();

        GViS::IO::ReadResult failedResult;
        failedResult.path       = node->path;
        failedResult.status     = GViS::IO::ReadStatus::FileNotFound;
        failedResult.errMessage = QStringLiteral("not found");
        emit m_dataManager->fileReady(taskId, failedResult, GViS::IO::ImportRole::ProjectData);
        emit m_dataManager->ioFinished(taskId, false);

        m_controller->onRequestDataLoad(node->id);
        QCOMPARE(startedSpy.count(), 2);
        QVERIFY(node->data == nullptr);
    }

    void testRemovesNodeAndMarksSessionDirty() {
        auto node = std::make_shared<DataNode>(nullptr, "Node to remove");
        m_registry->registerNode(node);
        QSignalSpy dirtySpy(m_controller.get(), &ImportController::markSessionDirty);

        m_controller->removeNodeObject(node->id);

        QVERIFY(!m_registry->getNode(node->id));
        QCOMPARE(dirtySpy.count(), 1);
    }

  private:
    static QString createGasBin(const QString& path, double timestamp) {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            return {};

        QDataStream stream(&file);
        stream.setByteOrder(QDataStream::LittleEndian);
        stream << qint32(1) << timestamp;
        for (int index = 0; index < 9; ++index)
            stream << double(index);
        stream << qint32(0);
        return path;
    }

    static QString createGasV2_3Bin(const QString& path, double timestamp) {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly))
            return {};

        QDataStream stream(&file);
        stream.setByteOrder(QDataStream::LittleEndian);
        stream << qint32(1) << timestamp;
        for (int index = 0; index < 10; ++index)
            stream << double(index);
        stream << qint32(0);
        return path;
    }

    std::unique_ptr<TaskManager>        m_taskManager;
    std::unique_ptr<DataManager>        m_dataManager;
    std::unique_ptr<ObjectRegistry>     m_registry;
    std::unique_ptr<FileSchemeRegistry> m_fileSchemeRegistry;
    std::unique_ptr<ImportController>   m_controller;
};

QTEST_GUILESS_MAIN(TestImportController)
#include "TestImportController.moc"
