#pragma once

#include "Common/Enums/IOEnums.h"
#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUuid>

namespace GViS::Core {
class DataManager;
class ObjectRegistry;
class FileSchemeRegistry;
} // namespace GViS::Core

namespace GViS::Core::Controllers {

class ImportFilesWorkflow;

class ImportExperimentWorkflow final : public QObject {
    Q_OBJECT
  public:
    explicit ImportExperimentWorkflow(ImportFilesWorkflow*  filesWorkflow,
                                      Core::ObjectRegistry* objectRegistry,
                                      QObject*              parent = nullptr);

    void start(const QString& experimentPath, IO::ModelingProgrammVersion version);
    void start(const QStringList&          filePaths,
               const QString&              experimentName,
               IO::ModelingProgrammVersion version);

  signals:
    void taskStarted(const QUuid&               taskId,
                     const QUuid&               experimentId,
                     int                        totalFiles,
                     const QMap<QString, QUuid>& schemeIdsByPath);

  private:
    ImportFilesWorkflow*  m_filesWorkflow;
    Core::ObjectRegistry* m_objectRegistry;
};

} // namespace GViS::Core::Controllers
