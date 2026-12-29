#include "PropertyInspector.h"
#include "ColorMapComboBox.h"
#include "ColorMapEditorDialog.h"
#include "Common/Enums/LayerEnums.h"
#include "Core/AppCore/AppCore.h"
#include "Core/AppCore/ImportController.h"
#include "Core/AppCore/LayerController.h"
#include "Core/AppCore/ProjectController.h"
#include "SettingsEditorWidget.h"
#include "Structures/ColormapPresets.h"
#include "Visualize/ColorMapManager/ColorMapManager.h"
#include "ui_PropertyInspector.h"
#include <QSignalBlocker>
#include <qcheckbox.h>
#include <qcombobox.h>
#include <qcustomplot.h>
#include <qelapsedtimer.h>
#include <qicon.h>
#include <qmessagebox.h>
#include <qnamespace.h>
#include <qobject.h>
#include <qoverload.h>
#include <qslider.h>
#include <qspinbox.h>
#include <quuid.h>
#include <qvariant.h>

namespace GViS::UI {
PropertyInspector::PropertyInspector(Core::AppCore* app, QWidget* parent)
    : QWidget(parent), ui(new Ui::PropertyInspector), m_app(app) {
    ui->setupUi(this);
    ui->colorbarWidget->setColorMap(GViS::Visualize::ColorMapPresets::getPresetByName("Plasma"));
    m_dynamicEditor = new SettingsEditorWidget(this);
    if (ui->scrollArea_DynamicProperties) {
        // Если у ScrollArea еще нет внутреннего виджета-контейнера, создаем его
        if (!ui->scrollArea_DynamicProperties->widget()) {
            QWidget* container = new QWidget();
            container->setLayout(new QVBoxLayout());
            ui->scrollArea_DynamicProperties->setWidget(container);
            ui->scrollArea_DynamicProperties->setWidgetResizable(true);
        }
        // Добавляем наш инспектор в компоновщик scroll area
        ui->scrollArea_DynamicProperties->widget()->layout()->addWidget(m_dynamicEditor);
    } else if (this->layout()) {
        // Фолбэк: если scroll area нет, просто кидаем в самый низ главного layout'а панели
        this->layout()->addWidget(m_dynamicEditor);
    }
    // Выключаем панель, пока ничего не выбрано
    this->setEnabled(false);
    setupUiLogic();
}

PropertyInspector::~PropertyInspector() {
    delete ui;
}

void PropertyInspector::setupUiLogic() {
    // 1. Заполняем палитры
    ui->combo_colormap->clear();
    ui->combo_colormap->setIconSize(QSize(50, 18));
    auto& manager = Visualize::ColorMapManager::instance();
    for (auto colorMap : manager.getAllMaps()) {
        QIcon icon = manager.createColorMapIcon(colorMap);
        ui->combo_colormap->addItem(icon,          // палитра
                                    colorMap.name, // название
                                    colorMap.id    // Прячем Enum в UserData
        );
    }

    //  2. Коннектим сигналы UI к слотамв
    connect(ui->combo_colormap,
            QOverload<int>::of(&QComboBox::currentIndexChanged),
            this,
            [this](int index) { handlePaletteChange(index); });
    connect(ui->combo_colormap,
            &ColorMapComboBox::newButtonClicked,
            this,
            [this]() { handleCreateCustomPalete(); });
    connect(ui->combo_colormap,
            &ColorMapComboBox::editButtonClicked,
            this,
            [this]() { handleEditPalete(); });

    connect(ui->combo_current_column,
            QOverload<int>::of(&QComboBox::currentIndexChanged),
            this,
            &PropertyInspector::handleCurrentVisualizeColumnChange);
    connect(&Visualize::ColorMapManager::instance(),
            &Visualize::ColorMapManager::paleteAdded,
            this,
            &PropertyInspector::handleColorMapAdded);
    connect(ui->checkBox_colorbarOrientation, &QCheckBox::toggled, [this](bool isChecked) {
        ui->colorbarWidget->setOrientation(isChecked);
    });
}

void PropertyInspector::populatePaletteCombo(ColorMapComboBox* combo) {
    if (!combo) return;

    const QUuid currentId = combo->currentData().toUuid();
    QSignalBlocker blocker(combo);
    combo->clear();
    combo->setIconSize(QSize(50, 18));

    auto& manager = Visualize::ColorMapManager::instance();
    for (const auto& colorMap : manager.getAllMaps()) {
        combo->addItem(manager.createColorMapIcon(colorMap), colorMap.name,
                       colorMap.id);
    }

    const int currentIndex = combo->findData(currentId);
    if (currentIndex >= 0) combo->setCurrentIndex(currentIndex);
}

ColorMapComboBox* PropertyInspector::createPaletteToolBarControl(QWidget* parent) {
    m_toolBarColorMap = new ColorMapComboBox(parent);
    populatePaletteCombo(m_toolBarColorMap);
    m_toolBarColorMap->setEditable(true);
    m_toolBarColorMap->lineEdit()->setReadOnly(true);
    m_toolBarColorMap->lineEdit()->installEventFilter(m_toolBarColorMap);
    m_toolBarColorMap->setProperty("keepPopupOpenOnSelection", true);
    m_toolBarColorMap->setShowCurrentPaletteInHeader(false);
    m_toolBarColorMap->setCurrentIndex(-1);
    m_toolBarColorMap->setHeaderText(tr("Color Palettes"));

    connect(m_toolBarColorMap,
            QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int index) {
                if (index >= 0)
                    m_toolBarSelectedPaletteId = m_toolBarColorMap->itemData(index).toUuid();
                handlePaletteChange(m_toolBarColorMap, index);
                if (!m_toolBarHasLayer) {
                    QSignalBlocker blocker(m_toolBarColorMap);
                    m_toolBarColorMap->setProperty("keepPopupOpenOnSelection", true);
                    m_toolBarColorMap->setShowCurrentPaletteInHeader(false);
                    m_toolBarColorMap->setHeaderText(tr("Color Palettes"));
                }
            });
    connect(m_toolBarColorMap, &ColorMapComboBox::newButtonClicked, this,
            [this]() { handleCreateCustomPalete(m_toolBarColorMap); });
    connect(m_toolBarColorMap, &ColorMapComboBox::editButtonClicked, this,
            [this]() { handleEditPalete(m_toolBarColorMap); });

    updateWidgets();
    return m_toolBarColorMap;
}

void PropertyInspector::handleColorMapAdded(const Visualize::ColorMap& map) {
    auto& manager = Visualize::ColorMapManager::instance();
    QIcon icon    = manager.createColorMapIcon(map);
    ui->combo_colormap->removeItem(
        ui->combo_colormap->findData(map.id)); // Удаляем старую запись, если она есть
    ui->combo_colormap->addItem(icon, map.name, map.id);
    // 6. Обновляем комбобокс без срабатывания сигналов
    QSignalBlocker blocker(ui->combo_colormap);
    // Выбираем свежедобавленную палитру
    ui->combo_colormap->setCurrentIndex(ui->combo_colormap->count() - 1);
    if (m_toolBarColorMap) {
        populatePaletteCombo(m_toolBarColorMap);
        const auto layer = m_app->layerController()->getLayerById(m_currentElementId);
        QSignalBlocker toolbarBlocker(m_toolBarColorMap);
        if (layer) {
            m_toolBarColorMap->setProperty("keepPopupOpenOnSelection", false);
            m_toolBarColorMap->setCurrentIndex(m_toolBarColorMap->findData(map.id));
            m_toolBarColorMap->setShowCurrentPaletteInHeader(true);
        } else {
            m_toolBarColorMap->setProperty("keepPopupOpenOnSelection", true);
            m_toolBarColorMap->setHeaderText(tr("Color Palettes"));
            m_toolBarColorMap->setShowCurrentPaletteInHeader(false);
        }
    }
    auto layer = m_app->layerController()->getLayerById(m_currentElementId);
    if (!layer)
        return;

    layer->getSettings()->setColorMapId(map.id);
    ui->colorbarWidget->setColorMap(map);
    layer->getView().lock()->render();
}
void PropertyInspector::handleCreateCustomPalete() {
    if (m_currentNodeId.isNull())
        return;

    auto layer      = m_app->layerController()->getLayerById(m_currentElementId);
    auto paleteId   = layer->getSettings()->colorMapId();
    auto baseMapOpt = GViS::Visualize::ColorMapManager::instance().getMap(paleteId);
    if (!baseMapOpt.has_value()) {
        QMessageBox::warning(this, "Ошибка", "Текущая палитра не найдена. Невозможно создать на ее основе.");
        return;
    }
    Visualize::ColorMap baseMap = baseMapOpt.value();

    ColorMapEditorDialog dialog(baseMap, ColorMapEditorDialog::Mode::Create, this);
    connect(&dialog,
            &ColorMapEditorDialog::savePaletteRequested,
            m_app->projectController(),
            &GViS::Core::Controllers::ProjectController::savePalette);
    connect(&dialog,
            &ColorMapEditorDialog::loadPaletteRequested,
            m_app->projectController(),
            &GViS::Core::Controllers::ProjectController::loadPalette);
    connect(m_app->projectController(),
            &GViS::Core::Controllers::ProjectController::paletteLoaded,
            &dialog,
            &ColorMapEditorDialog::onPaletteLoaded);
    if (dialog.exec() == QDialog::Accepted) {
        Visualize::ColorMap customMap = dialog.getEditedMap();
        auto& manager = Visualize::ColorMapManager::instance();
        manager.AddCustomMap(customMap);
    }
}

void PropertyInspector::handleCreateCustomPalete(ColorMapComboBox* combo) {
    auto& manager = Visualize::ColorMapManager::instance();
    QUuid colorMapId;
    if (combo == m_toolBarColorMap) {
        colorMapId = m_toolBarSelectedPaletteId;
    } else if (combo) {
        colorMapId = combo->currentData().toUuid();
    }

    if (colorMapId.isNull())
        colorMapId = Visualize::ColorMapPresets::getPresetByName("Plasma").id;

    const auto baseMapOpt = manager.getMap(colorMapId);
    if (!baseMapOpt.has_value()) {
        QMessageBox::warning(this, "Ошибка",
                             "Текущая палитра не найдена. Невозможно создать на ее основе.");
        return;
    }

    ColorMapEditorDialog dialog(baseMapOpt.value(), ColorMapEditorDialog::Mode::Create, this);
    connect(&dialog,
            &ColorMapEditorDialog::savePaletteRequested,
            m_app->projectController(),
            &GViS::Core::Controllers::ProjectController::savePalette);
    connect(&dialog,
            &ColorMapEditorDialog::loadPaletteRequested,
            m_app->projectController(),
            &GViS::Core::Controllers::ProjectController::loadPalette);
    connect(m_app->projectController(),
            &GViS::Core::Controllers::ProjectController::paletteLoaded,
            &dialog,
            &ColorMapEditorDialog::onPaletteLoaded);
    if (dialog.exec() == QDialog::Accepted) {
        Visualize::ColorMapManager::instance().AddCustomMap(dialog.getEditedMap());
    }
}
void PropertyInspector::handleEditPalete() {
    if (m_currentNodeId.isNull())
        return;

    auto layer      = m_app->layerController()->getLayerById(m_currentElementId);
    auto nodeId     = layer->getSettings()->colorMapId();
    auto baseMapOpt = GViS::Visualize::ColorMapManager::instance().getMap(nodeId);

    if (!baseMapOpt.has_value()) {
        QMessageBox::warning(this, "Ошибка", "Текущая палитра не найдена. Невозможно отредактировать.");
        return;
    }
    if (baseMapOpt.value().isPreset) {
        QMessageBox::warning(this,
                             "Ошибка",
                             "Невозможно редактировать пресет. Создайте копию палитры и редактируйте ее.");
        return;
    }
    Visualize::ColorMap baseMap = baseMapOpt.value();

    ColorMapEditorDialog dialog(baseMap, ColorMapEditorDialog::Mode::Edit, this);
    connect(&dialog,
            &ColorMapEditorDialog::savePaletteRequested,
            m_app->projectController(),
            &GViS::Core::Controllers::ProjectController::savePalette);
    connect(&dialog,
            &ColorMapEditorDialog::loadPaletteRequested,
            m_app->projectController(),
            &GViS::Core::Controllers::ProjectController::loadPalette);
    connect(m_app->projectController(),
            &GViS::Core::Controllers::ProjectController::paletteLoaded,
            &dialog,
            &ColorMapEditorDialog::onPaletteLoaded);
    if (dialog.exec() == QDialog::Accepted) {
        Visualize::ColorMap editedMap = dialog.getEditedMap();
        editedMap.id       = baseMap.id;
        editedMap.isPreset = false;

        auto& manager = GViS::Visualize::ColorMapManager::instance();
        manager.AddCustomMap(editedMap);
    }
}

void PropertyInspector::handleEditPalete(ColorMapComboBox* combo) {
    auto& manager = Visualize::ColorMapManager::instance();
    QUuid colorMapId;
    if (combo == m_toolBarColorMap) {
        colorMapId = m_toolBarSelectedPaletteId;
    } else if (combo) {
        colorMapId = combo->currentData().toUuid();
    }

    if (colorMapId.isNull()) {
        QMessageBox::warning(this, "Ошибка", "Сначала выберите палитру для редактирования.");
        return;
    }

    const auto baseMapOpt = manager.getMap(colorMapId);

    if (!baseMapOpt.has_value()) {
        QMessageBox::warning(this, "Ошибка", "Текущая палитра не найдена. Невозможно отредактировать.");
        return;
    }
    if (baseMapOpt.value().isPreset) {
        QMessageBox::warning(this,
                             "Ошибка",
                             "Невозможно редактировать пресет. Создайте копию палитры и редактируйте ее.");
        return;
    }
    ColorMapEditorDialog dialog(baseMapOpt.value(), ColorMapEditorDialog::Mode::Edit, this);
    connect(&dialog,
            &ColorMapEditorDialog::savePaletteRequested,
            m_app->projectController(),
            &GViS::Core::Controllers::ProjectController::savePalette);
    connect(&dialog,
            &ColorMapEditorDialog::loadPaletteRequested,
            m_app->projectController(),
            &GViS::Core::Controllers::ProjectController::loadPalette);
    connect(m_app->projectController(),
            &GViS::Core::Controllers::ProjectController::paletteLoaded,
            &dialog,
            &ColorMapEditorDialog::onPaletteLoaded);
    if (dialog.exec() == QDialog::Accepted) {
        Visualize::ColorMap editedMap = dialog.getEditedMap();
        editedMap.id       = baseMapOpt->id;
        editedMap.isPreset = false;

        auto& manager = GViS::Visualize::ColorMapManager::instance();
        manager.AddCustomMap(editedMap);
    }
}

void PropertyInspector::handleCurrentVisualizeColumnChange(int index) {
    if (m_currentNodeId.isNull())
        return;

    QString fieldName = ui->combo_current_column->itemText(index);
    auto    layer     = m_app->layerController()->getLayerById(m_currentElementId);
    layer->getSettings()->setColorByField(fieldName);
    updateWidgets();
}

void PropertyInspector::setCurrentElement(const QUuid& id, Models::DataTreeItem::Type type) {
    // Если id пустой или выбран не слой — блокируем панель и сбрасываем id
    if (id.isNull() || type != Models::DataTreeItem::Type::LayerItem) {
        m_toolBarHasLayer = false;
        if (m_toolBarColorMap) {
            QSignalBlocker blocker(m_toolBarColorMap);
            m_toolBarColorMap->setProperty("keepPopupOpenOnSelection", true);
            m_toolBarColorMap->setShowCurrentPaletteInHeader(false);
            m_toolBarColorMap->setHeaderText(tr("Color Palettes"));
        }
        return;
    }
    // Сюда доходим только если выбран корректный слой
    auto layer = m_app->layerController()->getLayerById(id);
    if (layer) {
        m_currentElementId = layer->layerId();
        m_currentNodeId    = layer->dataNodeId();
        m_toolBarHasLayer = true;
        this->setEnabled(true);
    }
    updateWidgets();
}
void PropertyInspector::updateWidgets() {
    auto node  = m_app->importController()->getNodeById(m_currentNodeId);
    auto layer = m_app->layerController()->getLayerById(m_currentElementId);
    if (!node || !layer)
        return;

    // Блокируем сигналы, чтобы установка значений в UI не вызвала обратную команду в Core
    QSignalBlocker blocker(this);
    QSignalBlocker comboBlocker(ui->combo_colormap);
    QSignalBlocker comboBlocker1(ui->combo_current_column);
    if (node->data) {
        ui->combo_current_column->clear();
        for (const auto& fieldName : node->data->particleData().getFields())
            ui->combo_current_column->addItem(fieldName);
    }
    int index;
    // Устанавливаем текущее выбранное поле из настроек ноды
    index = ui->combo_current_column->findText(layer->getSettings()->colorByField());
    if (index != -1) {
        ui->combo_current_column->setCurrentIndex(index);
    }
    // Устанавливаем текущую палитру в комбобоксе
    index = ui->combo_colormap->findData(QVariant::fromValue(layer->getSettings()->colorMapId()));
    if (index != -1) {
        ui->combo_colormap->setCurrentIndex(index);
        handlePaletteChange(index);
        if (m_toolBarColorMap) {
            QSignalBlocker blocker(m_toolBarColorMap);
            m_toolBarColorMap->setProperty("keepPopupOpenOnSelection", false);
            m_toolBarColorMap->setCurrentIndex(
                m_toolBarColorMap->findData(layer->getSettings()->colorMapId()));
            m_toolBarColorMap->setShowCurrentPaletteInHeader(true);
            m_toolBarSelectedPaletteId = layer->getSettings()->colorMapId();
        }
    }

    m_dynamicEditor->setSettings(layer->getSettings().get());
    ui->colorbarWidget->setSettings(layer->getSettings().get());
}

void PropertyInspector::handlePaletteChange(int index) {
    handlePaletteChange(ui->combo_colormap, index);
}

void PropertyInspector::handlePaletteChange(ColorMapComboBox* combo, int index) {
    if (!combo || index < 0) return;

    const auto colorMapId = combo->itemData(index).toUuid();
    const auto colorMap = Visualize::ColorMapManager::instance().getMap(colorMapId);
    if (!colorMap.has_value()) return;

    if (combo == m_toolBarColorMap && !m_toolBarHasLayer) {
        m_toolBarSelectedPaletteId = colorMapId;
        return;
    }

    ui->colorbarWidget->setColorMap(colorMap.value());
    if (combo != ui->combo_colormap) {
        if (combo == m_toolBarColorMap)
            m_toolBarSelectedPaletteId = colorMapId;
        QSignalBlocker blocker(ui->combo_colormap);
        ui->combo_colormap->setCurrentIndex(ui->combo_colormap->findData(colorMapId));
    }

    if (m_currentNodeId.isNull()) return;
    auto layer        = m_app->layerController()->getLayerById(m_currentElementId);
    if (!layer) return;
    layer->getSettings()->setColorMapId(colorMapId);
    layer->getView().lock()->render();
}

} // namespace GViS::UI