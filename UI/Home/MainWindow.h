#pragma once
#include "Core/AppCore/AppCore.h"
#include "LayerExplorerWidget.h"
#include "PropertyInspector.h"
#include "TimeLineWidget.h"
#include "Visualize/Views/AbstractView.h"
#include <QMainWindow>
#include <QObject>
#include <QPalette>
#include <QProgressDialog>
#include <memory>
#include <qaction.h>
#include <qdockwidget.h>
#include <qmainwindow.h>
#include <qobject.h>
#include <qpalette.h>
#include <qtmetamacros.h>
#include <quuid.h>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
} // namespace Ui
QT_END_NAMESPACE

namespace GViS::UI {
class ToastNotification;

class MainWindow : public QMainWindow {
    Q_OBJECT
  public:
    explicit MainWindow(Core::AppCore* app, QWidget* parent = nullptr);
    ~MainWindow();

    static qreal interfaceScale();
    static void  applyInterfaceScale(qreal scale);

  private slots:
    void handleRenderUpdate(); // запрос на обновление сцены
    void resetCamera();
    void handleCameraViewChange(int index); // TODO
    void handleBackgroundChange(QAction* action);
    void axesVisibleToggled(bool visible);
    void gridVisibleToggled(bool visible);
    // void handleVideoExport();
    void handleProjectSave();
    void handleProjectOpen();
    void handleInterfaceScaleAction(QAction* action);
    void handleSavePathSelection();
    void handleSessionStateChange(const GViS::Session::CurrentSession& session);
    // void handleExportFinished(bool success);
    void handleLayerSelectionsChange(const QList<LayerExplorerWidget::SelectedItem>& ids);
    void handleViewCreated(const QUuid& viewId, Visualize::Views::ViewType type);
    void handleViewRemoved(const QUuid& viewId); // TODO: реализовать удаление доков для удаленных окон
    void handleLayerSelectionChange(const QUuid& layerId);

  private:
    GViS::Core::AppCore* m_app;
    Ui::MainWindow*      ui;
    // std::unique_ptr<QProgressDialog>     m_exportProgressDialog;
    std::unique_ptr<LayerExplorerWidget> m_layerExplorerWidget; //
    std::unique_ptr<PropertyInspector>   m_propertyInspector;   // TODO: изменить название widget
    std::unique_ptr<TimeLineWidget>      m_timeSliderWidget;
    std::unique_ptr<ToastNotification>   m_toastNotification;
    QComboBox*                           cameraComboBox;

    // стили для интерфейса
    QPalette m_systemPalette;
    bool     m_systemThemeActive = false;
    QString  m_defaultStyleSheet;
    QString  m_gvisStyleSheet;
    QString  m_defaultLightStyleSheet;
    QString  m_defaultDarkStyleSheet;
    QString  m_defaultSystemStyleSheet;
    QString  m_gvisLightStyleSheet;
    QString  m_gvisDarkStyleSheet;
    QString  m_gvisSystemStyleSheet;

    QActionGroup* m_scaleGroup        = nullptr;
    QAction*      m_customScaleAction = nullptr;

    QMap<QUuid, QDockWidget*> m_viewDockWidgets; // для хранения соответствия между viewId и их доками
    QUuid                     m_primaryViewId;
    QWidget*                  m_primaryViewContainer = nullptr;
    void                      loadStyles();
    void                      setDefaultLightStyle();
    void                      setDefaultDarkStyle();
    void                      setDefaultSystemStyle();
    void                      setGvisLightStyle();
    void                      setGvisDarkStyle();
    void                      setGvisSystemStyle();
    void updateToolButtonIcons();
    void updateMenuIcons();
    void                      setupSlots();

  protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
};
} // namespace GViS::UI