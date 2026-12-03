#include "ImportFilesWorkflow.h"
#include "Core/DataManager/DataManager.h"
#include "Core/FileSchemeRegistry/FileSchemeRegistry.h"
#include "Core/ObjectRegistry/ObjectRegistry.h"
#include <QFileInfo>
#include "IO/ReaderFactory.h"

namespace GViS::Core::Controllers {

ImportFilesWorkflow::ImportFilesWorkflow(Core::DataManager*        dataManager,
                                         Core::ObjectRegistry*     objectRegistry,
                                         Core::FileSchemeRegistry* fileSchemeRegistry,
                                         QObject*                  parent)
    : QObject(parent),
      m_dataManager(dataManager),
      m_objectRegistry(objectRegistry),
      m_fileSchemeRegistry(fileSchemeRegistry) {
    connect(m_dataManager,
            &Core::DataManager::metadataReady,
            this,
            [this](const QUuid& taskId, const IO::MetadataResult& result, IO::ImportRole) {
                auto task = m_metadataTasks.find(taskId);
                if (task != m_metadataTasks.end())
                    task->metadata.append(result);
            });
    connect(m_dataManager,
            &Core::DataManager::ioFinished,
            this,
            [this](const QUuid& taskId, bool) {
                auto task = m_metadataTasks.find(taskId);
                if (task == m_metadataTasks.end())
                    return;

                emit metadataBatchReady(taskId,
                                        task->experimentId,
                                        task->metadata,
                                        task->schemeIdsByPath);
                m_metadataTasks.erase(task);
            });
}

void ImportFilesWorkflow::start(const QStringList&          paths,
                                IO::ModelingProgrammVersion version,
                                const QUuid&                targetExperimentId) {
    if (paths.isEmpty() || !m_dataManager || !m_fileSchemeRegistry)
        return;

    QList<IO::BatchTask> tasks;
    QMap<QString, QUuid> schemeIdsByPath;
    for (const auto& path : paths) {
        const auto    fileInfo = QFileInfo(path);
        IO::PresetKey key;
        key.format          = IO::Utils::getFormat(fileInfo.fileName());
        key.type            = IO::Utils::getEntityType(fileInfo.fileName());
        key.mpv             = version;
        const auto schemeId = m_fileSchemeRegistry->findPresetId(key);
        if (!schemeId.has_value())
            continue;
        const auto scheme = m_fileSchemeRegistry->getReadScheme(*schemeId);
        if (scheme.has_value()) {
            tasks.append({path, *scheme});
            schemeIdsByPath.insert(path, *schemeId);
        }
    }

    if (tasks.isEmpty())
        return;

    const bool importMetadataOnly = !targetExperimentId.isNull();
    const auto taskId = importMetadataOnly
                            ? m_dataManager->importBatchMetadataAsync(tasks)
                            : (tasks.size() == 1
                                   ? m_dataManager->importDataAsync(tasks.first().path,
                                                                    tasks.first().scheme)
                                   : m_dataManager->importBatchDataAsync(tasks));
    if (!taskId.isNull())
        emit taskStarted(taskId, targetExperimentId, tasks.size(), schemeIdsByPath);
    if (importMetadataOnly && !taskId.isNull()) {
        m_metadataTasks.insert(taskId, {targetExperimentId, schemeIdsByPath, {}});
    }
}

} // namespace GViS::Core::Controllers
