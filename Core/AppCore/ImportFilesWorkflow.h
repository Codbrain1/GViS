#pragma once

#include "Common/Enums/IOEnums.h"
#include "IO/ReadResult.h"
#include <QList>
#include <QMap>
#include <QObject>
#include <QSet>
#include <QStringList>
#include <QUuid>

namespace GViS::Core {
class DataManager;
class ObjectRegistry;
class FileSchemeRegistry;
} // namespace GViS::Core

namespace GViS::Core::Controllers {

class ImportFilesWorkflow final : public QObject {
    Q_OBJECT
  public:
    explicit ImportFilesWorkflow(Core::DataManager*        dataManager,
                                 Core::ObjectRegistry*     objectRegistry,
                                 Core::FileSchemeRegistry* fileSchemeRegistry,
                                 QObject*                  parent = nullptr);

    void start(const QStringList&          paths,
               IO::ModelingProgrammVersion version,
               const QUuid&                targetExperimentId = {});

  signals:
    void duplicateFileSkipped(const QString& filePath);
    void taskStarted(const QUuid&               taskId,
                     const QUuid&               experimentId,
                     int                        totalFiles,
                     const QMap<QString, QUuid>& schemeIdsByPath);
    void metadataBatchReady(const QUuid&                     taskId,
                            const QUuid&                     experimentId,
                            const QList<IO::MetadataResult>& metadata,
                            const QMap<QString, QUuid>&      schemeIdsByPath);

  private:
    struct MetadataTask {
        QUuid                       experimentId;
        QMap<QString, QUuid>        schemeIdsByPath;
        QList<IO::MetadataResult> metadata;
    };

    Core::DataManager*        m_dataManager;
    Core::ObjectRegistry*     m_objectRegistry;
    Core::FileSchemeRegistry* m_fileSchemeRegistry;
    QMap<QUuid, MetadataTask> m_metadataTasks;
    QMap<QUuid, QSet<QString>> m_pendingPathsByTask;
    QSet<QString> m_pendingPaths;
};

} // namespace GViS::Core::Controllers
