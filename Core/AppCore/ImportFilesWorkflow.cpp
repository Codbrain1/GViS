#include "ImportFilesWorkflow.h"
#include "Core/DataManager/DataManager.h"
#include "Core/FileSchemeRegistry/FileSchemeRegistry.h"
#include "Core/ObjectRegistry/ObjectRegistry.h"
#include <QFileInfo>
#include <QSet>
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
                const auto pendingPaths = m_pendingPathsByTask.take(taskId);
                for (const auto& path : pendingPaths)
                    m_pendingPaths.remove(path);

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
    QSet<QString>         pathsInRequest;
    for (const auto& path : paths) {
        const QString normalizedPath = Core::ObjectRegistry::filePathKey(path);
        if (normalizedPath.isEmpty())
            continue;

        const bool alreadyImported =
            m_objectRegistry && m_objectRegistry->findNodeByFilePath(normalizedPath);
        if (pathsInRequest.contains(normalizedPath) || m_pendingPaths.contains(normalizedPath) ||
            alreadyImported) {
            emit duplicateFileSkipped(path);
            continue;
        }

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
            pathsInRequest.insert(normalizedPath);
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
    if (!taskId.isNull()) {
        m_pendingPathsByTask.insert(taskId, pathsInRequest);
        m_pendingPaths.unite(pathsInRequest);
        emit taskStarted(taskId, targetExperimentId, tasks.size(), schemeIdsByPath);
    }
    if (importMetadataOnly && !taskId.isNull()) {
        m_metadataTasks.insert(taskId, {targetExperimentId, schemeIdsByPath, {}});
    }
}

} // namespace GViS::Core::Controllers
