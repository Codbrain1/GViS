#include "MainWindow.h"

#include <qaction.h>
#include <qcombobox.h>
#include <qcontainerfwd.h>
#include <qdockwidget.h>
#include <qfile.h>
#include <qfiledialog.h>
#include <qfileinfo.h>
#include <qlist.h>
#include <qloggingcategory.h>
#include <qmainwindow.h>
#include <qmenu.h>
#include <qmessagebox.h>
#include <qnamespace.h>
#include <qobject.h>
#include <qpushbutton.h>
#include <qsharedpointer.h>
#include <qtextstream.h>
#include <qtoolbutton.h>
#include <quuid.h>

#include <QActionGroup>
#include <QApplication>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QImage>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QStyleHints>
#include <QToolButton>
#include <QWidgetAction>
#include <memory>

#include "Common/Logger/Logger.h"
#include "Core/AppCore/AppCore.h"
#include "Core/AppCore/ImportController.h"
#include "Core/AppCore/ProjectController.h"
#include "Core/AppCore/VideoController.h"
#include "Core/AppCore/ViewController.h"
#include "Core/DataManager/DataManager.h"
#include "Core/ViewManager/ViewManager.h"
#include "Enums/ViewEnums.h"
#include "Enums/VisualizeBaseEnums.h"
#include "LayerExplorerWidget.h"
#include "Models/DataTreeModel/DataTreeModel.h"
#include "PropertyInspector.h"
#include "TimeLineWidget.h"
#include "ToastNotification.h"
#include "ViewContainerWidget.h"
#include "Visualize/Views/View3D/AbstractView3D.h"
#include "ui_newmainwindow.h"

namespace {
constexpr qreal kMinimumInterfaceScale = 0.5;
constexpr qreal kMaximumInterfaceScale = 3.0;
constexpr qreal kDefaultInterfaceScale = 1.0;

qreal clampInterfaceScale(const qreal scale) {
  return qBound(kMinimumInterfaceScale, scale, kMaximumInterfaceScale);
}

QPalette makeGvisPalette(const bool dark) {
  QPalette palette;

  const QColor window = dark ? QColor("#0D1117") : QColor("#F8FAFC");
  const QColor panel = dark ? QColor("#161B26") : QColor("#FFFFFF");
  const QColor alternate = dark ? QColor("#1C2333") : QColor("#F1F5F9");
  const QColor border = dark ? QColor("#262E40") : QColor("#E2E8F0");
  const QColor text = dark ? QColor("#E6EDF3") : QColor("#0F172A");
  const QColor mutedText = dark ? QColor("#8B949E") : QColor("#64748B");
  const QColor accent = QColor("#5A7CFF");
  const QColor accentText = Qt::white;
  const QColor link = dark ? QColor("#B87CFF") : QColor("#7B3FE4");

  const auto setColorForAllGroups = [&palette](const QPalette::ColorRole role,
                                               const QColor& color) {
    palette.setColor(QPalette::Active, role, color);
    palette.setColor(QPalette::Inactive, role, color);
    palette.setColor(QPalette::Disabled, role, color);
  };

  setColorForAllGroups(QPalette::Window, window);
  setColorForAllGroups(QPalette::WindowText, text);
  setColorForAllGroups(QPalette::Base, panel);
  setColorForAllGroups(QPalette::AlternateBase, alternate);
  setColorForAllGroups(QPalette::Text, text);
  setColorForAllGroups(QPalette::Button, panel);
  setColorForAllGroups(QPalette::ButtonText, text);
  setColorForAllGroups(QPalette::Highlight, accent);
  setColorForAllGroups(QPalette::HighlightedText, accentText);
  setColorForAllGroups(QPalette::Link, link);
  setColorForAllGroups(QPalette::Mid, border);
  setColorForAllGroups(QPalette::Midlight, border.lighter(dark ? 135 : 110));
  setColorForAllGroups(QPalette::Dark, border.darker(dark ? 130 : 110));
  setColorForAllGroups(QPalette::Light, panel.lighter(dark ? 130 : 102));
  setColorForAllGroups(QPalette::ToolTipBase, panel);
  setColorForAllGroups(QPalette::ToolTipText, text);
  setColorForAllGroups(QPalette::BrightText, accentText);

  palette.setColor(QPalette::Disabled, QPalette::WindowText, mutedText);
  palette.setColor(QPalette::Disabled, QPalette::Text, mutedText);
  palette.setColor(QPalette::Disabled, QPalette::ButtonText, mutedText);

  return palette;
}

QPalette makeDefaultPalette(const bool dark) {
  QPalette palette;

  const QColor window = dark ? QColor("#282828") : QColor("#F5F5F5");
  const QColor panel = dark ? QColor("#1E1E1E") : QColor("#FFFFFF");
  const QColor alternate = dark ? QColor("#323232") : QColor("#F0F0F0");
  const QColor text = dark ? Qt::white : Qt::black;
  const QColor button = dark ? QColor("#323232") : QColor("#F5F5F5");
  const QColor border = dark ? QColor("#555555") : QColor("#C0C0C0");
  const QColor accent = dark ? QColor("#2878D7") : QColor("#3399FF");
  const QColor link = dark ? QColor("#78AAF0") : QColor("#0000EE");

  const auto setColorForAllGroups = [&palette](const QPalette::ColorRole role,
                                               const QColor& color) {
    palette.setColor(QPalette::Active, role, color);
    palette.setColor(QPalette::Inactive, role, color);
    palette.setColor(QPalette::Disabled, role, color);
  };

  setColorForAllGroups(QPalette::Window, window);
  setColorForAllGroups(QPalette::WindowText, text);
  setColorForAllGroups(QPalette::Base, panel);
  setColorForAllGroups(QPalette::AlternateBase, alternate);
  setColorForAllGroups(QPalette::Text, text);
  setColorForAllGroups(QPalette::Button, button);
  setColorForAllGroups(QPalette::ButtonText, text);
  setColorForAllGroups(QPalette::Highlight, accent);
  setColorForAllGroups(QPalette::HighlightedText, Qt::white);
  setColorForAllGroups(QPalette::Link, link);
  setColorForAllGroups(QPalette::Mid, border);
  setColorForAllGroups(QPalette::Midlight,
                       dark ? QColor("#666666") : QColor("#DDDDDD"));
  setColorForAllGroups(QPalette::Dark,
                       dark ? QColor("#151515") : QColor("#999999"));
  setColorForAllGroups(QPalette::Light, dark ? QColor("#444444") : Qt::white);
  setColorForAllGroups(QPalette::ToolTipBase, panel);
  setColorForAllGroups(QPalette::ToolTipText, text);
  setColorForAllGroups(QPalette::BrightText, Qt::red);

  const QColor disabledText = dark ? QColor("#888888") : QColor("#808080");
  palette.setColor(QPalette::Disabled, QPalette::WindowText, disabledText);
  palette.setColor(QPalette::Disabled, QPalette::Text, disabledText);
  palette.setColor(QPalette::Disabled, QPalette::ButtonText, disabledText);

  return palette;
}

QString loadStyleSheet(const QString& resourcePath) {
  QFile styleFile(resourcePath);
  if (!styleFile.open(QFile::ReadOnly | QFile::Text)) return {};

  QTextStream stream(&styleFile);
  return stream.readAll();
}

bool systemThemeIsDark(const QPalette& fallbackPalette) {
  const Qt::ColorScheme colorScheme = qApp->styleHints()->colorScheme();
  if (colorScheme == Qt::ColorScheme::Dark) return true;
  if (colorScheme == Qt::ColorScheme::Light) return false;
  return fallbackPalette.color(QPalette::Window).lightness() < 128;
}

QIcon tintIcon(const QIcon& icon, const QColor& color, const QSize& size) {
  const QPixmap source = icon.pixmap(size);
  if (source.isNull()) return icon;

  QImage image = source.toImage().convertToFormat(QImage::Format_ARGB32);
  for (int y = 0; y < image.height(); ++y) {
    for (int x = 0; x < image.width(); ++x) {
      const int alpha = qAlpha(image.pixel(x, y));
      if (alpha == 0) continue;
      image.setPixelColor(
          x, y, QColor(color.red(), color.green(), color.blue(), alpha));
    }
  }

  return QIcon(QPixmap::fromImage(image));
}

bool isToolButtonIconStateEvent(const QEvent::Type type) {
  return type == QEvent::Enter || type == QEvent::Leave ||
         type == QEvent::MouseButtonPress || type == QEvent::MouseButtonRelease;
}

}  // namespace

namespace GViS::UI {
MainWindow::MainWindow(Core::AppCore* app, QWidget* parent)
    : QMainWindow(parent), m_app(app), ui(new Ui::MainWindow) {
  // инициализируем ui файл
  ui->setupUi(this);

  // Настройка действий масштаба и восстановление сохраненного значения.
  {
    m_scaleGroup = new QActionGroup(this);
    m_scaleGroup->setExclusive(true);
    for (QAction* action : {ui->action_scale_100, ui->action_scale_125,
                            ui->action_scale_150, ui->action_scale_200}) {
      m_scaleGroup->addAction(action);
    }
    m_customScaleAction = ui->action_scale_custom;
    m_scaleGroup->addAction(m_customScaleAction);

    const qreal currentScale = interfaceScale();
    QAction* selectedAction = nullptr;
    for (QAction* action : m_scaleGroup->actions()) {
      if (action->data().isValid() &&
          qFuzzyCompare(action->data().toReal(), currentScale)) {
        selectedAction = action;
        break;
      }
    }

    if (selectedAction) {
      selectedAction->setChecked(true);
    } else {
      m_customScaleAction->setChecked(true);
      m_customScaleAction->setText(tr("Произвольное значение (%1%)...")
                                       .arg(qRound(currentScale * 100.0)));
    }
  }

  // Размер из .ui используется как базовый, а стартовое окно подстраивается под
  // экран.
  if (const QScreen* screen = QGuiApplication::primaryScreen()) {
    const QRect availableGeometry = screen->availableGeometry();
    const int width =
        qMin(1280, qMax(800, availableGeometry.width() * 85 / 100));
    const int height =
        qMin(736, qMax(600, availableGeometry.height() * 85 / 100));
    resize(width, height);
    move(availableGeometry.center() - rect().center());
  }

  loadStyles();
  setDefaultSystemStyle();

  m_toastNotification = std::make_unique<ToastNotification>(this);
  setDockOptions(QMainWindow::AllowNestedDocks | QMainWindow::AllowTabbedDocks |
                 QMainWindow::AnimatedDocks | QMainWindow::GroupedDragging);

  // Вызываем инициализацию ядра
  m_app->initialize();

  // инициализируем меню слоев LayerExplorerWidget
  //--------------------------------------------------
  m_layerExplorerWidget = std::make_unique<LayerExplorerWidget>(app);
  ui->dockWidget_LayerExplorer->setWidget(m_layerExplorerWidget.get());
  ui->dockWidget_LayerExplorer->setSizePolicy(QSizePolicy::Expanding,
                                              QSizePolicy::Expanding);
  ui->dockWidget_LayerExplorer->setMinimumWidth(
      m_layerExplorerWidget->minimumWidth());
  // инициализируем меню настроек слоя PropertyInspector
  //--------------------------------------------------
  m_propertyInspector = std::make_unique<PropertyInspector>(app);
  ui->dock_properties->setWidget(m_propertyInspector.get());
  ui->dock_properties->setVisible(false);
  // инициализация Timeslider
  //--------------------------------------------------
  m_timeSliderWidget = std::make_unique<TimeLineWidget>(app);
  ui->dock_timeSlider->setWidget(m_timeSliderWidget.get());
  ui->dock_timeSlider->setVisible(true);
  updateToolButtonIcons();
  updateMenuIcons();

  // Базовая схема должна быть создана до первого view. Центральный виджет
  // остается пустой рабочей областью QMainWindow и поддерживает корректное
  // дерево QDockAreaLayout для перетаскивания разделителей.
  addDockWidget(Qt::LeftDockWidgetArea, ui->dockWidget_LayerExplorer);
  addDockWidget(Qt::RightDockWidgetArea, ui->dock_properties);
  addDockWidget(Qt::BottomDockWidgetArea, ui->dock_timeSlider);
  setCorner(Qt::BottomLeftCorner, Qt::LeftDockWidgetArea);
  setCorner(Qt::BottomRightCorner, Qt::BottomDockWidgetArea);
  // --- ПОДГОТОВКА ДИАЛОГА ПРОГРЕССА ---
  //--------------------------------------------------

  // m_exportProgressDialog =
  //     std::make_unique<QProgressDialog>(tr("Video Rendering..."),
  //     tr("Cancel"), 0, 100, this);
  // m_exportProgressDialog->setWindowTitle(tr("Exporting Video"));
  // m_exportProgressDialog->setWindowModality(Qt::WindowModal); // Блокируем
  // главное окно m_exportProgressDialog->setAutoClose(true);
  // m_exportProgressDialog->setAutoReset(true);
  // m_exportProgressDialog->reset(); // Скрываем по умолчанию

  {
    using namespace GViS::Visualize::Views::View3D;
    cameraComboBox = new QComboBox(this);
    cameraComboBox->addItem(tr("Сверху"),
                            QVariant::fromValue(CameraViewType::XY_Top));
    cameraComboBox->addItem(tr("Спереди"),
                            QVariant::fromValue(CameraViewType::XZ_Front));
    cameraComboBox->addItem(tr("Справа"),
                            QVariant::fromValue(CameraViewType::YZ_Right));
    cameraComboBox->addItem(tr("Изометрия"),
                            QVariant::fromValue(CameraViewType::Iso));
    ui->mainToolBar->insertWidget(ui->action_bg_settings, cameraComboBox);

    auto* paletteCombo = m_propertyInspector->createPaletteToolBarControl(this);
    paletteCombo->setToolTip(tr("Color Palettes"));
    paletteCombo->setMinimumWidth(150);
    paletteCombo->setEditable(true);
    paletteCombo->lineEdit()->setReadOnly(true);
    ui->mainToolBar->insertWidget(ui->action_bg_settings, paletteCombo);

    // 4. Добавляем небольшой визуальный отступ (чтобы не слипалось с соседней
    // кнопкой)
    ui->mainToolBar->insertSeparator(ui->action_bg_settings);
  }
  if (auto* btn = qobject_cast<QToolButton*>(
          ui->mainToolBar->widgetForAction(ui->action_bg_settings))) {
    btn->setMenu(ui->menu_bg);  // Берем уже готовое меню из UI
    btn->setPopupMode(QToolButton::InstantPopup);
  }

  // подключаем слоты
  setupSlots();
  m_app->viewController()->createView(Visualize::Views::ViewType::OpenGL3D);
}

void MainWindow::handleViewCreated(const QUuid& viewId,
                                   Visualize::Views::ViewType type) {
  if (viewId.isNull()) {
    qCCritical(LogUI) << "Failed to create view!";
    return;
  }

  auto view = m_app->viewController()->getView(viewId);
  if (!view || !view->getWidget()) {
    qCCritical(LogUI) << "View created but not found in AppCore!";
    return;
  }
  auto viewWidget = view->getWidget();

  const bool isPrimaryView =
      m_primaryViewContainer == nullptr && m_viewDockWidgets.isEmpty();
  QWidget* viewContainer = viewWidget;
  if (auto view3D =
          dynamic_cast<GViS::Visualize::Views::AbstractView3D*>(view)) {
    viewContainer =
        new UI::ViewContainerWidget(viewWidget, view3D->sceneSettings(),
                                    isPrimaryView ? ui->centralwidget : this);
  }

  if (isPrimaryView) {
    // Рабочая область визуализации должна быть центральным виджетом, а не
    // еще одним dock-ом. Тогда разделитель Layer Explorer является обычным
    // разделителем между левым dock-ом и центральной областью.
    ui->verticalLayout_central->addWidget(viewContainer, 1);
    m_primaryViewId = viewId;
    m_primaryViewContainer = viewContainer;

    return;
  }

  const QString dockTitle = tr("View - %1").arg(view->viewName());
  auto* dock = new QDockWidget(dockTitle, this);
  dock->setObjectName(viewId.toString());
  dock->setFeatures(QDockWidget::DockWidgetClosable |
                    QDockWidget::DockWidgetMovable |
                    QDockWidget::DockWidgetFloatable);
  dock->setWidget(viewContainer);
  // Используем лямбду для передачи viewId
  connect(dock, &QDockWidget::destroyed, this, [this, viewId]() {
    //   m_viewDockWidgets.remove(viewId); QMetaObject::invokeMethod(m_app,
    //   "requestViewRemoval",
    //   Qt::QueuedConnection,
    //   Q_ARG(QUuid, viewId));
  });
  // 5. Размещение дока на форме. Все последующие view становятся вкладками
  // первой области визуализации, сохраняя место для будущих view.
  if (!m_viewDockWidgets.isEmpty()) {
    tabifyDockWidget(m_viewDockWidgets.values().first(), dock);
  } else {
    // Первый дополнительный view получает самостоятельную dock-область;
    // следующие view будут вкладками этой области.
    addDockWidget(Qt::RightDockWidgetArea, dock);
  }
  // Сохраняем в карту для управления жизненным циклом
  m_viewDockWidgets.insert(viewId, dock);

  // Выводим на передний план
  dock->show();
  dock->raise();
}

void MainWindow::handleViewRemoved(const QUuid& viewId) {
  if (viewId == m_primaryViewId && m_primaryViewContainer) {
    if (m_primaryViewContainer) {
      ui->verticalLayout_central->removeWidget(m_primaryViewContainer);
      auto view = m_app->viewController()->getView(viewId);
      auto* viewWidget = view ? view->getWidget() : nullptr;
      if (viewWidget && viewWidget != m_primaryViewContainer)
        viewWidget->setParent(nullptr);
      m_primaryViewContainer->setParent(nullptr);
      if (m_primaryViewContainer != viewWidget)
        m_primaryViewContainer->deleteLater();
    }
    m_primaryViewContainer = nullptr;
    m_primaryViewId = QUuid();
    return;
  }

  if (!m_viewDockWidgets.contains(viewId)) return;

  // Извлекаем указатель из мапы
  QDockWidget* dock = m_viewDockWidgets.take(viewId);

  if (dock) {
    // 1. Отключаем виджет от дока.
    // ЭТО ВАЖНО: Если этого не сделать, деструктор QDockWidget
    // попытается удалить renderWidget. Но им владеет ViewManager!
    // Обнуление предотвращает double-free crash.
    dock->setWidget(nullptr);

    // 2. Убираем из интерфейса
    removeDockWidget(dock);

    // 3. Планируем безопасное удаление самого объекта дока
    dock->deleteLater();
  }
}
void MainWindow::setupSlots() {
  // обработчик снизу вверх, например если потребуется синхронизировать
  // несколько окон (одновременно крутить)
  connect(m_app->viewController(),
          &GViS::Core::Controllers::ViewController::sceneUpdateRequested, this,
          &MainWindow::handleRenderUpdate, Qt::QueuedConnection);
  connect(m_app->dataTreeModel(),
          &GViS::Models::DataTreeModel::sceneUpdateRequested, this,
          &UI::MainWindow::handleRenderUpdate, Qt::QueuedConnection);
  connect(m_app->dataManager(), &GViS::Core::DataManager::fileReadFailed, this,
          [this](const QUuid&, const GViS::IO::ReadResult& result,
                 GViS::IO::ImportRole) {
            const QString fileName = QFileInfo(result.path).fileName();
            m_toastNotification->showError(
                tr("Ошибка чтения файла"),
                tr("Не удалось прочитать файл \"%1\".\n%2")
                    .arg(fileName.isEmpty() ? result.path : fileName,
                         result.errMessage));
          });
  connect(m_app->importController(),
          &GViS::Core::Controllers::ImportController::duplicateFileSkipped,
          this, [this](const QString& filePath) {
            m_toastNotification->showError(
                tr("Файл уже загружен"),
                tr("Файл \"%1\" нельзя загрузить повторно.")
                    .arg(QFileInfo(filePath).fileName()));
          });
  //----- ПОДКЛЮЧЕНИЕ СЛОТОТОВ LayerExplorerWidget -----

  // ---- Подключение кнопок QToolBar ----
  // работа со сценой
  connect(ui->action_reset_camera, &QAction::triggered, this,
          &MainWindow::resetCamera);
  connect(ui->action_toggle_axes, &QAction::toggled, this,
          &MainWindow::axesVisibleToggled);
  connect(ui->action_toggle_grid, &QAction::toggled, this,
          &MainWindow::gridVisibleToggled);

  // // запуск рендеринга видео
  // QAction* actionExport =
  //     ui->mainToolBar->addAction(QIcon::fromTheme("video-x-generic"),
  //     tr("Export Video"));
  // connect(actionExport, &QAction::triggered, this,
  // &MainWindow::handleVideoExport);

  // загрузка и сохранение проекта
  connect(ui->action_save_session, &QAction::triggered, this,
          &MainWindow::handleProjectSave);
  connect(ui->action_open_session, &QAction::triggered, this,
          &MainWindow::handleProjectOpen);

  // --- СОЗДАНИЕ АНИМАЦИИ ---
  // connect(m_exportProgressDialog.get(),
  //         &QProgressDialog::canceled,
  //         m_app->videoController(),
  //         &Core::Controllers::VideoController::cancelVideoExport);
  // connect(m_app->videoController(),
  //         &Core::Controllers::VideoController::exportProgressUpdated,
  //         this,
  //         [this](int current, int total) {
  //             m_exportProgressDialog->setMaximum(total);
  //             m_exportProgressDialog->setValue(current);
  //         });
  // connect(m_app->videoController(),
  //         &Core::Controllers::VideoController::exportFinished,
  //         this,
  //         &MainWindow::handleExportFinished);

  connect(m_layerExplorerWidget.get(), &LayerExplorerWidget::selectionChanged,
          this, &MainWindow::handleLayerSelectionsChange);
  connect(m_timeSliderWidget.get(), &TimeLineWidget::editLayerProperty, this,
          &MainWindow::handleLayerSelectionChange);

  connect(cameraComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
          this, &MainWindow::handleCameraViewChange);
  connect(ui->menu_bg, &QMenu::triggered, this,
          &MainWindow::handleBackgroundChange);

  // ---- Масштаб интерфейса ----
  connect(m_scaleGroup, &QActionGroup::triggered, this,
          &MainWindow::handleInterfaceScaleAction);

  const auto handleThemeSelection = [this](QAction* action) {
    if (!action) return;

    if (action == ui->action_theme_default_light) {
      setDefaultLightStyle();
    } else if (action == ui->action_theme_default_dark) {
      setDefaultDarkStyle();
    } else if (action == ui->action_theme_default_system) {
      setDefaultSystemStyle();
    } else if (action == ui->action_theme_gvis_light) {
      setGvisLightStyle();
    } else if (action == ui->action_theme_gvis_dark) {
      setGvisDarkStyle();
    } else if (action == ui->action_theme_gvis_system) {
      setGvisSystemStyle();
    }
  };

  connect(ui->menu_theme_default, &QMenu::triggered, this,
          handleThemeSelection);
  connect(ui->menu_theme_gvis, &QMenu::triggered, this, handleThemeSelection);
  connect(qApp->styleHints(), &QStyleHints::colorSchemeChanged, this,
          [this, handleThemeSelection](Qt::ColorScheme) {
            if (!m_systemThemeActive) return;

            QAction* systemThemeAction = nullptr;
            if (ui->action_theme_default_system->isChecked())
              systemThemeAction = ui->action_theme_default_system;
            else if (ui->action_theme_gvis_system->isChecked())
              systemThemeAction = ui->action_theme_gvis_system;

            if (!systemThemeAction) return;

            if (systemThemeAction == ui->action_theme_default_system)
              m_systemPalette = qApp->palette();
            handleThemeSelection(systemThemeAction);
          });

  connect(m_app->projectController(),
          &GViS::Core::Controllers::ProjectController::requestSavePathFromUI,
          this, &MainWindow::handleSavePathSelection);

  // 2. Обновление заголовка окна при изменении состояния сессии
  connect(m_app->projectController(),
          &GViS::Core::Controllers::ProjectController::sessionStateChanged,
          this, &MainWindow::handleSessionStateChange);

  // ---- РАБОТА С ОКНАМИ ----
  connect(m_app->viewController(),
          &GViS::Core::Controllers::ViewController::viewCreated, this,
          &MainWindow::handleViewCreated);
  connect(m_app->viewController(),
          &GViS::Core::Controllers::ViewController::viewRemoved, this,
          &MainWindow::handleViewRemoved);
  connect(m_layerExplorerWidget.get(),
          &LayerExplorerWidget::propertyInspectorVisibleRequested, this,
          [this](const bool isVisible) {
            ui->dock_properties->setVisible(isVisible);
            setCorner(Qt::BottomRightCorner, isVisible
                                                 ? Qt::RightDockWidgetArea
                                                 : Qt::BottomDockWidgetArea);
          });
  connect(ui->dock_properties, &QDockWidget::visibilityChanged, this,
          [this](const bool isVisible) {
            if (m_mainWindowVisibilityChanging ||
                (!isVisible && !this->isVisible()) || isMinimized())
              return;
            m_layerExplorerWidget->setPropertyInspectorVisible(isVisible);
          });
  connect(
      m_layerExplorerWidget.get(), &LayerExplorerWidget::layerStructureChanged,
      this,
      [this](Models::DataTreeModel::TreeMode mode) {
        if (mode == Models::DataTreeModel::TreeMode::ComponentView) {
          ui->dock_timeSlider->setVisible(false);
        } else {
          ui->dock_timeSlider->setVisible(true);
        }
      },
      Qt::ConnectionType::QueuedConnection);
  connect(ui->action_exit, &QAction::triggered, qApp, &QCoreApplication::quit);
}

qreal MainWindow::interfaceScale() {
  const QSettings settings(QStringLiteral("GViS"), QStringLiteral("GViS"));
  return clampInterfaceScale(
      settings.value(QStringLiteral("interfaceScale"), kDefaultInterfaceScale)
          .toDouble());
}

void MainWindow::applyInterfaceScale(const qreal scale) {
  const qreal clampedScale = clampInterfaceScale(scale);
  auto* app = qApp;
  static const QFont baseFont = app->font();

  QFont scaledFont = baseFont;
  if (baseFont.pointSizeF() > 0.0) {
    scaledFont.setPointSizeF(baseFont.pointSizeF() * clampedScale);
  } else if (baseFont.pixelSize() > 0) {
    scaledFont.setPixelSize(qRound(baseFont.pixelSize() * clampedScale));
  }
  app->setFont(scaledFont);
  app->setProperty("gvisInterfaceScale", clampedScale);

  const QString baseStyleSheet = app->property("gvisBaseStyleSheet").toString();
  const QString scaledStyleSheet =
      QStringLiteral("* { font-size: %1pt; }\n")
          .arg(scaledFont.pointSizeF(), 0, 'f', 2) +
      baseStyleSheet;
  app->setStyleSheet(scaledStyleSheet);
}

void MainWindow::handleInterfaceScaleAction(QAction* action) {
  if (!action) return;

  qreal scale = action->data().toReal();
  if (action == m_customScaleAction) {
    bool accepted = false;
    const int currentPercent = qRound(interfaceScale() * 100.0);
    const double percent = QInputDialog::getDouble(
        this, tr("Масштаб интерфейса"), tr("Введите масштаб в процентах:"),
        currentPercent, kMinimumInterfaceScale * 100.0,
        kMaximumInterfaceScale * 100.0, 1, &accepted);
    if (!accepted) {
      const qreal currentScale = interfaceScale();
      for (QAction* previousAction : m_scaleGroup->actions()) {
        if (previousAction != m_customScaleAction &&
            previousAction->data().isValid() &&
            qFuzzyCompare(previousAction->data().toReal(), currentScale)) {
          previousAction->setChecked(true);
          break;
        }
      }
      return;
    }

    scale = percent / 100.0;
    m_customScaleAction->setText(
        tr("Произвольное значение (%1%)...").arg(qRound(scale * 100.0)));
  }

  applyInterfaceScale(scale);
  QSettings settings(QStringLiteral("GViS"), QStringLiteral("GViS"));
  settings.setValue(QStringLiteral("interfaceScale"),
                    clampInterfaceScale(scale));
  for (QWidget* widget : QApplication::topLevelWidgets())
    widget->updateGeometry();
}

void MainWindow::handleLayerSelectionsChange(
    const QList<LayerExplorerWidget::SelectedItem>& ids) {
  if (ids.isEmpty()) {
    m_propertyInspector->setCurrentElement(QUuid(),
                                           Models::DataTreeItem::Type::Root);
  } else {
    // Берем первый выбранный элемент и передаем в инспектор
    m_propertyInspector->setCurrentElement(ids.first().id, ids.first().type);
  }
}
void MainWindow::handleLayerSelectionChange(const QUuid& layerId) {
  m_propertyInspector->setCurrentElement(layerId,
                                         Models::DataTreeItem::Type::LayerItem);
}
// void MainWindow::handleExportFinished(bool success) {
//     m_exportProgressDialog->reset(); // Прячем окно
//     if (success) {
//         QMessageBox::information(this, tr("Ready"), tr("Video saved
//         successfully!"));
//     } else {
//         QMessageBox::warning(this, tr("Cancel"), tr("Video export was
//         canceled or finished with an error."));
//     }
// }
void MainWindow::handleSessionStateChange(
    const GViS::Session::CurrentSession& session) {
  QString title =
      QString("GViS - %1%2")
          .arg(session.projectName.isEmpty() ? tr("New Project")
                                             : session.projectName)
          .arg(session.isDirty
                   ? "*"
                   : "");  // Звездочка, если есть несохраненные изменения
  setWindowTitle(title);

  qCDebug(LogSystem) << "Session state updated. Project:"
                     << session.projectName;
}
void MainWindow::handleSavePathSelection() {
  QString path = QFileDialog::getSaveFileName(this, tr("Save project as..."),
                                              "", tr("GViS Project (*.gvs)"));
  if (!path.isEmpty()) {
    // Устанавливаем путь в стейт и пробуем сохранить еще раз
    m_app->projectController()->saveCurrentProjectAs(path);
  }
}
// void MainWindow::handleVideoExport() {
//     // 1. Проверяем, выбран ли слой, который будем анимировать
//     auto selectedItems = m_layerExplorerWidget->getSelectedIds();
//     if (selectedItems.isEmpty()) {
//         QMessageBox::warning(this,
//                              tr("No layer selected"),
//                              tr("Please select a layer in the tree to export
//                              an animation based on it."));
//         return;
//     }
//     QUuid baseNodeId =
//         selectedItems.first().id; // Для простоты берем первый выбранный
//         слой. Можно расширить логику позже.

//     // 2. Выбираем файлы для анимации
//     QStringList files = QFileDialog::getOpenFileNames(this,
//                                                       tr("Select data files
//                                                       for animation"),
//                                                       "",
//                                                       tr("Bin Files
//                                                       (*.bin)"));
//     if (files.isEmpty())
//         return;

//     // 3. Выбираем куда сохранить видео
//     QString savePath =
//         QFileDialog::getSaveFileName(this, tr("Save video as..."), "",
//         tr("Video Files (*.ogv)"));
//     if (savePath.isEmpty())
//         return;

//     // TODO: Здесь можно добавить вызов QInputDialog для запроса `stride`
//     (шага кадров) у
//     // пользователя
//     int stride = 1;
//     int fps    = 16;
//     // 4. Показываем диалог загрузки и запускаем процесс
//     m_exportProgressDialog->setValue(0);
//     m_exportProgressDialog->show();

//     // m_app->videoController()->startVideoExport(baseNodeId, files,
//     savePath, stride, fps);
// }
MainWindow::~MainWindow() { delete ui; }

void MainWindow::loadStyles() {
  m_systemPalette = qApp->palette();
  m_defaultStyleSheet = loadStyleSheet(":/styles/defaultStyle.qss");
  m_gvisStyleSheet = loadStyleSheet(":/styles/gvisStyle.qss");
  m_defaultLightStyleSheet = loadStyleSheet(":/styles/defaultLight.qss");
  m_defaultDarkStyleSheet = loadStyleSheet(":/styles/defaultDark.qss");
  m_defaultSystemStyleSheet = loadStyleSheet(":/styles/defaultSystem.qss");
  m_gvisLightStyleSheet = loadStyleSheet(":/styles/gvisLight.qss");
  m_gvisDarkStyleSheet = loadStyleSheet(":/styles/gvisDark.qss");
  m_gvisSystemStyleSheet = loadStyleSheet(":/styles/gvisSystem.qss");
}

void MainWindow::resetCamera() {
  m_app->viewController()->resetCameraInAllViews();
}
void MainWindow::handleCameraViewChange(int index) {
  // Меняем камеру
  auto viewType = cameraComboBox->itemData(index)
                      .value<Visualize::Views::View3D::CameraViewType>();
  m_app->viewController()->setCameraViewInAllViews(viewType);
}
void MainWindow::handleBackgroundChange(QAction* action) {
  if (!action) return;

  // Смена цвета в рендерере
  if (action == ui->action_bg_black) {
    m_app->viewController()->setBackgroundColorInAllViews(0.0, 0.0, 0.0);
  } else if (action == ui->action_bg_white) {
    m_app->viewController()->setBackgroundColorInAllViews(1.0, 1.0, 1.0);
  }
  // Меняем текст на кнопке тулбара
  ui->action_bg_settings->setText(action->text());
  ui->action_bg_settings->setIcon(action->icon());
}
void MainWindow::setDefaultLightStyle() {
  m_systemThemeActive = false;
  qApp->styleHints()->setColorScheme(Qt::ColorScheme::Light);
  qApp->setPalette(makeDefaultPalette(false));
  qApp->setProperty(
      "gvisBaseStyleSheet",
      m_defaultStyleSheet + QLatin1Char('\n') + m_defaultLightStyleSheet);
  applyInterfaceScale(interfaceScale());
  updateToolButtonIcons();
  updateMenuIcons();
}

void MainWindow::setDefaultDarkStyle() {
  m_systemThemeActive = false;
  qApp->styleHints()->setColorScheme(Qt::ColorScheme::Dark);
  qApp->setPalette(makeDefaultPalette(true));
  qApp->setProperty(
      "gvisBaseStyleSheet",
      m_defaultStyleSheet + QLatin1Char('\n') + m_defaultDarkStyleSheet);
  applyInterfaceScale(interfaceScale());
  updateToolButtonIcons();
  updateMenuIcons();
}

void MainWindow::setDefaultSystemStyle() {
  m_systemThemeActive = false;
  qApp->styleHints()->unsetColorScheme();
  qApp->setPalette(m_systemPalette);
  m_systemThemeActive = true;
  qApp->setProperty(
      "gvisBaseStyleSheet",
      m_defaultStyleSheet + QLatin1Char('\n') + m_defaultSystemStyleSheet);
  applyInterfaceScale(interfaceScale());
  updateToolButtonIcons();
  updateMenuIcons();
}

void MainWindow::setGvisLightStyle() {
  m_systemThemeActive = false;
  qApp->styleHints()->setColorScheme(Qt::ColorScheme::Light);
  qApp->setPalette(makeGvisPalette(false));
  qApp->setProperty("gvisBaseStyleSheet", m_gvisStyleSheet + QLatin1Char('\n') +
                                              m_gvisLightStyleSheet);
  applyInterfaceScale(interfaceScale());
  updateToolButtonIcons();
  updateMenuIcons();
}

void MainWindow::setGvisDarkStyle() {
  m_systemThemeActive = false;
  qApp->styleHints()->setColorScheme(Qt::ColorScheme::Dark);
  qApp->setPalette(makeGvisPalette(true));
  qApp->setProperty("gvisBaseStyleSheet", m_gvisStyleSheet + QLatin1Char('\n') +
                                              m_gvisDarkStyleSheet);
  applyInterfaceScale(interfaceScale());
  updateToolButtonIcons();
  updateMenuIcons();
}

void MainWindow::setGvisSystemStyle() {
  m_systemThemeActive = false;
  qApp->styleHints()->unsetColorScheme();
  qApp->setPalette(makeGvisPalette(systemThemeIsDark(m_systemPalette)));
  m_systemThemeActive = true;
  qApp->setProperty("gvisBaseStyleSheet", m_gvisStyleSheet + QLatin1Char('\n') +
                                              m_gvisSystemStyleSheet);
  applyInterfaceScale(interfaceScale());
  updateToolButtonIcons();
  updateMenuIcons();
}

void MainWindow::updateToolButtonIcons() {
  for (QToolButton* button : findChildren<QToolButton*>()) {
    if (!button->property("gvisOriginalIcon").isValid()) {
      button->setProperty("gvisOriginalIcon",
                          QVariant::fromValue(button->icon()));
    }

    const QIcon originalIcon =
        button->property("gvisOriginalIcon").value<QIcon>();
    if (originalIcon.isNull()) continue;

    const QPalette::ColorGroup group =
        button->isEnabled() ? QPalette::Active : QPalette::Disabled;
    const QColor color =
        (button->isChecked() || button->underMouse() || button->isDown())
            ? QColor(Qt::white)
            : button->palette().color(group, QPalette::WindowText);
    const QSize iconSize =
        button->iconSize().isValid() ? button->iconSize() : QSize(16, 16);
    button->setIcon(tintIcon(originalIcon, color, iconSize));

    if (!button->property("gvisIconColorConnected").toBool()) {
      button->setProperty("gvisIconColorConnected", true);
      button->installEventFilter(this);
      connect(button, &QToolButton::toggled, this,
              &MainWindow::updateToolButtonIcons);
    }
  }
}

void MainWindow::updateMenuIcons() {
  for (QMenu* menu : findChildren<QMenu*>()) {
    menu->installEventFilter(this);
    for (QAction* action : menu->actions()) {
      if (!action->property("gvisOriginalIcon").isValid()) {
        action->setProperty("gvisOriginalIcon",
                            QVariant::fromValue(action->icon()));
      }

      const QIcon originalIcon =
          action->property("gvisOriginalIcon").value<QIcon>();
      if (originalIcon.isNull()) continue;

      const bool active = action == menu->activeAction();
      const QPalette::ColorGroup group =
          action->isEnabled() ? QPalette::Active : QPalette::Disabled;
      const QColor color =
          active ? QColor(Qt::white)
                 : menu->palette().color(group, QPalette::WindowText);
      action->setIcon(tintIcon(originalIcon, color, QSize(16, 16)));
    }
  }
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
  if (qobject_cast<QToolButton*>(watched) &&
      isToolButtonIconStateEvent(event->type())) {
    updateToolButtonIcons();
  }
  if (qobject_cast<QMenu*>(watched) &&
      (event->type() == QEvent::MouseMove || event->type() == QEvent::Show ||
       event->type() == QEvent::Hide)) {
    updateMenuIcons();
  }
  return QMainWindow::eventFilter(watched, event);
}

bool MainWindow::event(QEvent* event) {
  const QEvent::Type type = event->type();
  if (type == QEvent::Hide || type == QEvent::Show) {
    m_mainWindowVisibilityChanging = true;
    const bool handled = QMainWindow::event(event);
    if (type == QEvent::Show) m_mainWindowVisibilityChanging = false;
    return handled;
  }

  return QMainWindow::event(event);
}

void MainWindow::axesVisibleToggled(bool visible) {
  m_app->viewController()->setAxesVisibleInAllViews(visible);
}
void MainWindow::gridVisibleToggled(bool visible) {
  m_app->viewController()->setGridVisibleInAllViews(visible);
}
// ------------------------- слоты обработка действий пользователя
// ------------------------------
void MainWindow::handleRenderUpdate() {
  m_app->viewController()->getViewManager()->renderAllViews();
}

void MainWindow::handleProjectSave() {
  m_app->projectController()->saveCurrentProject();
}

void MainWindow::handleProjectOpen() {
  QString path =
      QFileDialog::getOpenFileName(this, tr("Open project..."), "",
                                   tr("GViS Project (*.gvs);;All Files (*)"));

  if (!path.isEmpty()) {
    m_app->projectController()->openProject(path);
  }
}
}  // namespace GViS::UI