#pragma once
#include "Common/Enums/IOEnums.h"
#include "Common/Enums/LayerEnums.h"
#include "Common/Enums/ViewEnums.h"
#include "Common/Enums/VisualizeBaseEnums.h"
#include "Common/Structures/FileSchemeStructures.h"
#include "Visualize/Layers/LayerSettings.h"
#include <QColor>
#include <QList>
#include <QMap>
#include <qlist.h>
#include <qsharedpointer.h>
#include <qtmetamacros.h>
#include <quuid.h>
#include <qvariant.h>
#include "ColormapPresets.h"
#include "DataNodeMetaData.h"
#include "FileSchemeRegistry.h"
#include <float.h>

namespace GViS::Session {
Q_NAMESPACE

enum class ProjectFormat { Json, Xml };
Q_ENUM_NS(ProjectFormat)

class ExperimentDTO {
    Q_GADGET
    Q_PROPERTY(int version MEMBER version)
    Q_PROPERTY(QUuid id MEMBER id)
    Q_PROPERTY(QString name MEMBER name)
    Q_PROPERTY(QList<QUuid> snapshots MEMBER snapshots)
  public:
    int          version = 1;
    QUuid        id;
    QString      name;
    QList<QUuid> snapshots;

    bool operator==(const ExperimentDTO& other) const = default;
};

class SnapshotDTO {
    Q_GADGET
    Q_PROPERTY(int version MEMBER version)
    Q_PROPERTY(QUuid id MEMBER id)
    Q_PROPERTY(QString name MEMBER name)
    Q_PROPERTY(double timestamp MEMBER timestamp)
    Q_PROPERTY(QList<QUuid> nodes MEMBER nodes)
  public:
    int          version = 1;
    QUuid        id;
    QString      name;
    double       timestamp;
    QList<QUuid> nodes;

    bool operator==(const SnapshotDTO& other) const = default;
};

class DataNodeDTO {
    Q_GADGET
    Q_PROPERTY(int version MEMBER version)
    Q_PROPERTY(QUuid id MEMBER id)
    Q_PROPERTY(QString name MEMBER name)
    Q_PROPERTY(QString path MEMBER path)
    Q_PROPERTY(Visualize::EntityType type MEMBER type)
    Q_PROPERTY(GViS::Core::DataNodeMetaData stats MEMBER stats)
    Q_PROPERTY(IO::FileFormat format MEMBER format)

  public:
    int                          version = 1;
    QUuid                        id;
    QString                      name;
    QString                      path;
    Visualize::EntityType        type;
    GViS::Core::DataNodeMetaData stats;
    IO::FileFormat               format;
    QUuid scheme; // обрабатывается через отдельные методы потому что это variant
    bool  operator==(const DataNodeDTO&) const = default;
};

class ObjectRegistryDTO {
    Q_GADGET
    Q_PROPERTY(int version MEMBER version)
    Q_PROPERTY(QList<ExperimentDTO> experiments MEMBER experiments)
    Q_PROPERTY(QList<SnapshotDTO> snapshots MEMBER snapshots)
    Q_PROPERTY(QList<DataNodeDTO> nodes MEMBER nodes)
  public:
    int                version = 1;
    QList<ExperimentDTO> experiments;
    QList<SnapshotDTO>   snapshots;
    QList<DataNodeDTO>   nodes;
    bool                 operator==(const ObjectRegistryDTO&) const = default;
};

class ViewDTO {
    Q_GADGET
    Q_PROPERTY(int version MEMBER version)
    Q_PROPERTY(QUuid id MEMBER id)
    Q_PROPERTY(QString name MEMBER name)
    Q_PROPERTY(Visualize::Views::ViewType type MEMBER type)
    Q_PROPERTY(QVariantMap settings MEMBER settings)

  public:
    int                        version = 1;
    QUuid                      id;
    QString                    name;
    Visualize::Views::ViewType type;
    QVariantMap                settings; // сериализуемый вариант настроек конкретного типа View
    bool                       operator==(const ViewDTO&) const = default;
};

class ViewManagerDTO {
    Q_GADGET
    Q_PROPERTY(int version MEMBER version)
    Q_PROPERTY(QUuid mainViewId MEMBER mainViewId)
    Q_PROPERTY(QList<ViewDTO> views MEMBER views)
  public:
    int            version = 1;
    QUuid          mainViewId;
    QList<ViewDTO> views;
    bool           operator==(const ViewManagerDTO&) const = default;
};

class LayerDTO {
    Q_GADGET
    Q_PROPERTY(int version MEMBER version)
    Q_PROPERTY(QUuid layerId MEMBER layerId)
    Q_PROPERTY(QUuid nodeId MEMBER nodeId)
    Q_PROPERTY(QUuid viewId MEMBER viewId)
    Q_PROPERTY(QString name MEMBER name)
    Q_PROPERTY(bool isSynced MEMBER isSynced)
    Q_PROPERTY(GViS::Visualize::Layers::RenderLayerType renderType MEMBER renderType)
    Q_PROPERTY(QVariantMap settings MEMBER settings)
  public:
    int                                version = 1;
    QUuid                              layerId;
    QUuid                              nodeId;   // На какой DataNode ссылается
    QUuid                              viewId;   // В каком окне отрисовывается
    QString                            name;     // Имя слоя (может отличаться от имени DataNode)
    bool                               isSynced; // Синхронизирован ли слой с мастер-
    Visualize::Layers::RenderLayerType renderType;
    QVariantMap settings; // сериализуемый вариант настроек конкретного типа View
    bool        operator==(const LayerDTO&) const = default;
};

class LayerManagerDTO {
    Q_GADGET
    Q_PROPERTY(int version MEMBER version)
    Q_PROPERTY(QList<LayerDTO> layers MEMBER layers)
  public:
    int                 version = 1;
    QList<LayerDTO> layers;
    bool            operator==(const LayerManagerDTO&) const = default;
};

class FileSchemeRegistryDTO {
    Q_GADGET
    Q_PROPERTY(int version MEMBER version)
    Q_PROPERTY(QList<GViS::IO::ReadSchemeUI> readSchemes MEMBER readSchemes)
    Q_PROPERTY(QList<GViS::IO::WriteSchemeUI> writeSchemes MEMBER writeSchemes)
  public:
    int                    version = 1;
    QList<IO::ReadSchemeUI>  readSchemes;
    QList<IO::WriteSchemeUI> writeSchemes;
    bool operator==(const FileSchemeRegistryDTO&) const = default;
};

class ColorMapManagerDTO {
    Q_GADGET
    Q_PROPERTY(int version MEMBER version)
    Q_PROPERTY(QList<GViS::Visualize::ColorMap> colorMaps MEMBER colorMaps)
  public:
    int                       version = 1;
    QList<Visualize::ColorMap> colorMaps;
    bool                       operator==(const ColorMapManagerDTO&) const = default;
};

class VideoPlayerLayerDTO {
    Q_GADGET
    Q_PROPERTY(int version MEMBER version)
    Q_PROPERTY(QUuid sourceLayerId MEMBER sourceLayerId)
    Q_PROPERTY(QVariantMap settings MEMBER settings)
  public:
    int        version = 1;
    QUuid       sourceLayerId;
    QVariantMap settings;
    bool        operator==(const VideoPlayerLayerDTO&) const = default;
};

class VideoPlayerDTO {
    Q_GADGET
    Q_PROPERTY(int version MEMBER version)
    Q_PROPERTY(QUuid experimentId MEMBER experimentId)
    Q_PROPERTY(QUuid referenceSnapshotId MEMBER referenceSnapshotId)
    Q_PROPERTY(QUuid currentSnapshotId MEMBER currentSnapshotId)
    Q_PROPERTY(QList<VideoPlayerLayerDTO> layers MEMBER layers)
  public:
    int                        version = 1;
    QUuid                      experimentId;
    QUuid                      referenceSnapshotId;
    QUuid                      currentSnapshotId;
    QList<VideoPlayerLayerDTO> layers;
    bool                       operator==(const VideoPlayerDTO&) const = default;
};

class ProjectDTO {
    Q_GADGET
    Q_PROPERTY(int formatVersion MEMBER formatVersion)
    Q_PROPERTY(QString programVersion MEMBER programVersion)
    Q_PROPERTY(GViS::Session::ObjectRegistryDTO objregDTO MEMBER objregDTO)
    Q_PROPERTY(GViS::Session::ViewManagerDTO viewmanDTO MEMBER viewmanDTO)
    Q_PROPERTY(GViS::Session::LayerManagerDTO layermanDTO MEMBER layermanDTO)
    Q_PROPERTY(GViS::Session::FileSchemeRegistryDTO fileSchemeRegistryDTO MEMBER fileSchemeRegistryDTO)
    Q_PROPERTY(GViS::Session::ColorMapManagerDTO colormapmanDTO MEMBER colormapmanDTO)
    Q_PROPERTY(GViS::Session::VideoPlayerDTO videoPlayerDTO MEMBER videoPlayerDTO)

  public:
    int                formatVersion = 1;
#ifdef GVIS_PROGRAM_VERSION
    QString            programVersion = QStringLiteral(GVIS_PROGRAM_VERSION);
#else
    QString            programVersion = QStringLiteral("1.2");
#endif
    ObjectRegistryDTO  objregDTO;
    ViewManagerDTO     viewmanDTO;
    LayerManagerDTO    layermanDTO;
    FileSchemeRegistryDTO fileSchemeRegistryDTO;
    ColorMapManagerDTO colormapmanDTO;
    VideoPlayerDTO     videoPlayerDTO;
};

struct [[deprecated("Use DataNodeDTO instead")]] DataNodeState {
    std::shared_ptr<Visualize::Layers::LayerSettings> settings;
    QUuid                                             id;
    QString                                           label;
    QString                                           path;
    Visualize::EntityType                             type;
    GViS::Core::DataNodeMetaData                      stats;
    IO::FileFormat                                    format;
    IO::ReadScheme                                    scheme;
};

struct [[deprecated("Use LayerDTO instead")]] LayerState {
    QUuid                                             layerId;
    QUuid                                             nodeId;   // На какой DataNode ссылается
    QUuid                                             viewId;   // В каком окне отрисовывается
    std::shared_ptr<Visualize::Layers::LayerSettings> settings; // Настройки ИМЕННО ЭТОГО слоя
};

class [[deprecated("Use SnapshotDTO instead")]] SnapshotState { // TODO:: может оказаться излишним
};

struct [[deprecated("Use ProjectDTO instead")]] ProjectState {
    QString              version = "1.0";
    QString              projectName;
    QList<DataNodeState> nodesStates;
    QList<LayerState>    layersStates;
};

struct [[deprecated("Don't use this structure")]] CurrentSession {
    QString projectName;
    QString projectFilePath;
    bool    isDirty = false;
};
} // namespace GViS::Session

Q_DECLARE_METATYPE(GViS::Session::ExperimentDTO)
Q_DECLARE_METATYPE(GViS::Session::SnapshotDTO)
Q_DECLARE_METATYPE(GViS::Session::DataNodeDTO)
Q_DECLARE_METATYPE(GViS::Session::ObjectRegistryDTO)
Q_DECLARE_METATYPE(GViS::Session::ViewDTO)
Q_DECLARE_METATYPE(GViS::Session::ViewManagerDTO)
Q_DECLARE_METATYPE(GViS::Session::LayerDTO)
Q_DECLARE_METATYPE(GViS::Session::LayerManagerDTO)
Q_DECLARE_METATYPE(GViS::Session::FileSchemeRegistryDTO)
Q_DECLARE_METATYPE(GViS::Session::ColorMapManagerDTO)
Q_DECLARE_METATYPE(GViS::Session::VideoPlayerLayerDTO)
Q_DECLARE_METATYPE(GViS::Session::VideoPlayerDTO)
Q_DECLARE_METATYPE(GViS::Session::ProjectDTO)
Q_DECLARE_METATYPE(GViS::Session::ProjectFormat)