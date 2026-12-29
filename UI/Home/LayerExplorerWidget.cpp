#include "LayerExplorerWidget.h"
#include "Common/Logger/Logger.h"
#include "Core/AppCore/AppCore.h"
#include "Core/AppCore/VideoController.h"
#include "Core/AppCore/ViewController.h"
#include "Core/ObjectRegistry/ObjectRegistry.h"
#include "Enums/CoreEnums.h"
#include "Models/DataTreeModel/DataTreeModel.h"
#include "SelectExperimentDialog.h"
#include "Structures/ObjectRegistryStructures.h"
#include "ui_LayerExplorerWidget.h"
#include <Core/AppCore/ExperimentController.h>
#include <Core/AppCore/ImportController.h>
#include <Core/AppCore/LayerController.h>
#include <QActionGroup>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileSystemModel>
#include <QFontMetrics>
#include <QFormLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QMenu>
#include <QResizeEvent>
#include <QShowEvent>
#include <QTimer>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSortFilterProxyModel>
#include <QTabBar>
#include <QTreeView>
#include <QToolTip>
#include <QWidgetAction>

#include <limits>
#include <memory>
#include <qabstractitemmodel.h>
#include <qabstractspinbox.h>
#include <qaction.h>
#include <qactiongroup.h>
#include <qcombobox.h>
#include <qcontainerfwd.h>
#include <qfiledialog.h>
#include <qfileinfo.h>
#include <qheaderview.h>
#include <qlineedit.h>
#include <qloggingcategory.h>
#include <qmenu.h>
#include <qmessagebox.h>
#include <qnamespace.h>
#include <qobject.h>
#include <qpoint.h>
#include <qpushbutton.h>
#include <qtoolbutton.h>
#include <qtreeView.h>
#include <qtreeview.h>
#include <quuid.h>

namespace GViS::UI {
class CustomSortProxyModel : public QSortFilterProxyModel {
    Q_OBJECT
  public:
    enum class DataLoadFilter { All, Loaded, Unloaded };

    void setDataLoadFilter(DataLoadFilter filter) {
        if (m_dataLoadFilter == filter)
            return;

        m_dataLoadFilter = filter;
        invalidateFilter();
    }

    void setRegularExpressionFilterEnabled(bool enabled) {
        if (m_regularExpressionFilterEnabled == enabled)
            return;

        m_regularExpressionFilterEnabled = enabled;
        invalidateFilter();
    }

    void setRegularExpressionFilter(const QRegularExpression& expression) {
        if (m_regularExpressionFilter == expression)
            return;

        m_regularExpressionFilter = expression;
        invalidateFilter();
    }

  private:
    std::function<bool(const QModelIndex&, const QModelIndex&)> m_comparator;

    DataLoadFilter     m_dataLoadFilter = DataLoadFilter::All;
    QRegularExpression m_regularExpressionFilter;
    bool               m_regularExpressionFilterEnabled = false;

  public:
    CustomSortProxyModel(QObject* parent = nullptr) : QSortFilterProxyModel(parent) {
    }

    void setComparator(std::function<bool(const QModelIndex&, const QModelIndex&)> comp) {
        m_comparator = comp;
        invalidate(); // Заставляем модель пересортироваться
    }

  protected:
    bool lessThan(const QModelIndex& source_left, const QModelIndex& source_right) const override {
        if (m_comparator) {
            return m_comparator(source_left, source_right);
        }
        return QSortFilterProxyModel::lessThan(source_left, source_right);
    }

    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override {
        if (m_dataLoadFilter == DataLoadFilter::All && !m_regularExpressionFilterEnabled)
            return QSortFilterProxyModel::filterAcceptsRow(sourceRow, sourceParent);

        const QModelIndex index = sourceModel()->index(sourceRow, 0, sourceParent);
        return acceptsIndexOrDescendant(index) || hasMatchingAncestor(index);
    }

  private:
    bool acceptsIndexOrDescendant(const QModelIndex& index) const {
        if (matchesActiveFilters(index))
            return true;

        for (int row = 0; row < sourceModel()->rowCount(index); ++row) {
            if (acceptsIndexOrDescendant(sourceModel()->index(row, 0, index)))
                return true;
        }

        return false;
    }

    bool hasMatchingAncestor(QModelIndex index) const {
        for (QModelIndex parent = index.parent(); parent.isValid(); parent = parent.parent()) {
            if (matchesActiveFilters(parent))
                return true;
        }

        return false;
    }

    bool hasMatchingDataNodeAncestor(QModelIndex index) const {
        for (QModelIndex parent = index.parent(); parent.isValid(); parent = parent.parent()) {
            if (matchesDataNodeLoadFilter(parent))
                return true;
        }

        return false;
    }

    bool matchesDataNodeLoadFilter(const QModelIndex& index) const {
        if (index.data(Models::DataTreeModel::TypeRole).toInt() != Models::DataTreeItem::DataNode)
            return false;

        const bool isLoaded = sourceModel()
                                  ->index(index.row(), Models::DataTreeModel::MemoryColumn, index.parent())
                                  .data(Qt::DisplayRole)
                                  .toString() == "In RAM";
        return m_dataLoadFilter == DataLoadFilter::Loaded ? isLoaded : !isLoaded;
    }

    bool matchesActiveFilters(const QModelIndex& index) const {
        if (m_dataLoadFilter != DataLoadFilter::All && !matchesDataLoadFilter(index))
            return false;

        return !m_regularExpressionFilterEnabled || m_regularExpressionFilter.match(index.data(Qt::DisplayRole).toString()).hasMatch();
    }

    bool matchesDataLoadFilter(const QModelIndex& index) const {
        if (matchesDataNodeLoadFilter(index))
            return true;

        return hasMatchingDataNodeAncestor(index);
    }
};

LayerExplorerWidget::LayerExplorerWidget(Core::AppCore* app, QWidget* parent)
    : QWidget(parent), ui(new Ui::LayerExplorerWidget), m_app(app) {
    ui->setupUi(this);

    const int panelMinimumWidth = 160;
    setMinimumWidth(panelMinimumWidth);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    // 1. Подключаем готовую модель из AppCore к нашему QTreeView (ui->treeView_Layers)
    if (m_app && m_app->dataTreeModel()) {
        auto* actualDataModel = m_app->dataTreeModel(); // Получаем прямой указатель

        auto* proxyModel = new CustomSortProxyModel(this);
        proxyModel->setSourceModel(actualDataModel);
        proxyModel->setFilterKeyColumn(0); // Фильтруем по первой колонке (название слоя)
        proxyModel->setFilterCaseSensitivity(Qt::CaseInsensitive);
        proxyModel->setDynamicSortFilter(true);

        // В QTreeView устанавливаем ИМЕННО прокси-модель
        ui->treeView_Layers->setModel(proxyModel);

        // Сохраняем указатель в поле класса (если m_treeModel объявлен в хедере),
        m_treeModel = actualDataModel;

        // даем команду на первичное построение дерева. Сигналы гарантированно дойдут до UI.
        m_treeModel->rebuildTree();
        handleExpandAll();
    }
    // Настройки отображения
    ui->treeView_Layers->setContextMenuPolicy(Qt::CustomContextMenu);
    ui->treeView_Layers->setSelectionMode(QAbstractItemView::ExtendedSelection);
    ui->treeView_Layers->setAnimated(true);

    QHeaderView* header = ui->treeView_Layers->header();
    // Long layer names must not enlarge the whole dock automatically.
    header->setSectionResizeMode(0, QHeaderView::Interactive);
    header->setMinimumSectionSize(160);
    header->resizeSection(0, 200);
    // выбор версии программы моделирвоания для загрузки файлов
    ui->comboBox_fileStructure->setItemData(0, static_cast<int>(IO::ModelingProgrammVersion::V2));
    // ui->comboBox_fileStructure->setItemData(1, static_cast<int>(IO::ModelingProgrammVersion::V2_2));
    ui->comboBox_fileStructure->setItemData(1, static_cast<int>(IO::ModelingProgrammVersion::V2_3));

    // В конструкторе LayerExplorerWidget, после ui->setupUi(this);
    m_searchPopup = new QListWidget(this);
    // Делаем его плавающим окном-подсказкой без рамки
    m_searchPopup->setWindowFlags(Qt::ToolTip | Qt::FramelessWindowHint);
    // Запрещаем окну отбирать фокус клавиатуры у строки поиска
    m_searchPopup->setAttribute(Qt::WA_ShowWithoutActivating);
    m_searchPopup->setFocusPolicy(Qt::NoFocus);
    m_searchPopup->hide();

    ui->lineEdit_findLayer->setPlaceholderText("Search...");
    setupToolButtons();
    setupSlots();
    setupFileExplorer();

    // The tab bar must keep its labels usable when the dock becomes narrow.
    auto* tabBar = ui->tabWidget->tabBar();
    tabBar->setExpanding(false);
    tabBar->setUsesScrollButtons(true);
    tabBar->setElideMode(Qt::ElideRight);
}

LayerExplorerWidget::~LayerExplorerWidget() {
    delete ui;
}

QList<LayerExplorerWidget::SelectedItem> LayerExplorerWidget::getSelectedIds() const {
    QList<LayerExplorerWidget::SelectedItem> ids;
    auto                                     indexes = ui->treeView_Layers->selectionModel()->selectedRows(0);

    for (const QModelIndex& index : indexes) {
        QUuid id = index.data(Models::DataTreeModel::CustomRoles::IdRole).toUuid();
        if (!id.isNull()) {
            // Безопасно достаем тип через механизм ролей Qt (прокси обработает это сам)
            int  typeInt = index.data(Models::DataTreeModel::CustomRoles::TypeRole).toInt();
            auto type    = static_cast<Models::DataTreeItem::Type>(typeInt);

            ids.append({id, type});
        }
    }
    return ids;
}
void LayerExplorerWidget::setupSlots() {
    // --------- Менеджер Файлов ---------
    // изменение корневой директории для проводника файлов
    connect(ui->lineEdit_root_path, &QLineEdit::textChanged, this, &LayerExplorerWidget::handleRootPathChange);
    // выбор корневой директории для проводника файлов
    connect(ui->pushButton_change_root, &QPushButton::clicked, this, [this]() {
        const QString dirPath =
            QFileDialog::getExistingDirectory(this, tr("Пожалуйста выберите директорию"), m_root_path);
        handleRootPathChange(dirPath);
    });

    // --------- Менеджер слоев ---------
    // сообщает ядру об активации ноды
    connect(this,
            &LayerExplorerWidget::nodeSelectionActivated,
            m_app->layerController(),
            &GViS::Core::Controllers::LayerController::onNodeSelectionActivated,
            Qt::QueuedConnection);
    // отвечает за отображение меню с настройками
    connect(ui->toolButton_VisiblePropertyInspector,
            &QToolButton::toggled,
            this,
            &LayerExplorerWidget::propertyInspectorVisibleRequested);
    // изменение структуры отображения для проводника данных (слоев)
    connect(ui->comboBox_structureView,
            &QComboBox::currentIndexChanged,
            this,
            &LayerExplorerWidget::handleStructureViewChange);

    // изменение схемы чтения данных
    connect(ui->comboBox_fileStructure,
            &QComboBox::currentIndexChanged,
            this,
            &LayerExplorerWidget::handleReadSchenmeChange);
    // поиск в проводнике слоев
    connect(ui->lineEdit_findLayer, &QLineEdit::textChanged, this, &LayerExplorerWidget::handleFindLayerChange);
    // вызов отрисовки меню по нажатию ПКМ
    connect(ui->treeView_Layers,
            &QTreeView::customContextMenuRequested,
            this,
            &LayerExplorerWidget::handleShowCustomContexMenuForTreeViewElement);
    connect(ui->treeView_Layers,
            &QTreeView::doubleClicked,
            this,
            [this](const QModelIndex& index) {
                if (!index.isValid())
                    return;

                const auto type = static_cast<Models::DataTreeItem::Type>(
                    index.data(Models::DataTreeModel::CustomRoles::TypeRole).toInt());
                if (type == Models::DataTreeItem::Type::DataNode) {
                    const QUuid nodeId = index.data(Models::DataTreeModel::CustomRoles::IdRole).toUuid();
                    if (!nodeId.isNull())
                        emit nodeSelectionActivated(nodeId);
                }
            });
    // отправляет сигнал в MainWindow о том какая сейчас выбрана запись, что позволяет на лету менять вид
    // для меню настроек
    connect(ui->treeView_Layers->selectionModel(),
            &QItemSelectionModel::selectionChanged,
            this,
            &LayerExplorerWidget::handleNodeSelected);

    // удаление выбранных элементов
    connect(ui->toolButton_RemoveElement, &QToolButton::clicked, this, &LayerExplorerWidget::handleRemoveElement);

    if (m_app && m_app->dataTreeModel()) {
        connect(this,
                &LayerExplorerWidget::removalObjectRequested,
                m_app->importController(),
                &Core::Controllers::ImportController::removeNodeObject,
                Qt::QueuedConnection);
        connect(this,
                &LayerExplorerWidget::removalLayerRequested,
                m_app->layerController(),
                &Core::Controllers::LayerController::removeLayer,
                Qt::QueuedConnection);
    }
    connect(ui->toolButton_CollapseAll, &QToolButton::clicked, this, &LayerExplorerWidget::handleCollapseAll);
    connect(ui->toolButton_ExpandAll, &QToolButton::clicked, this, &LayerExplorerWidget::handleExpandAll);
    // Подключаем клик по элементу списка
    connect(m_searchPopup, &QListWidget::itemClicked, this, &LayerExplorerWidget::handleSearchResultClicked);

    // изменение отображаемого эксперимента
    connect(this,
            &LayerExplorerWidget::targetVisualiseExperimentChanged,
            m_app->videoController(),
            &GViS::Core::Controllers::VideoController::handleTargetExperimentChange);
    connect(this,
            &LayerExplorerWidget::snapshotCompleteForTimeSlider,
            m_app->videoController(),
            &GViS::Core::Controllers::VideoController::handleFixedEtalonSnapshot);
}

void LayerExplorerWidget::setupToolButtons() {
    const int textHeight = QFontMetrics(font()).height();
    const int buttonSize = qBound(24, textHeight + 6, 32);
    const int iconSize = qBound(16, textHeight, 20);

    for (auto* toolbutton : findChildren<QToolButton*>()) {
        toolbutton->setFixedSize(buttonSize, buttonSize);
        toolbutton->setIconSize(QSize(iconSize, iconSize));
    }

    for (auto* button : findChildren<QPushButton*>()) {
        button->setMinimumHeight(32);
    }

    for (auto* comboBox : findChildren<QComboBox*>()) {
        comboBox->setMinimumHeight(30);
    }

    for (auto* lineEdit : findChildren<QLineEdit*>()) {
        lineEdit->setMinimumHeight(30);
    }

    auto* layout = ui->horizontalLayout_3;
    layout->setContentsMargins(2, 2, 2, 2);
    layout->setSpacing(2);
    ui->horizontalSpacer->changeSize(0, 0, QSizePolicy::Ignored, QSizePolicy::Ignored);
    for (int i = 0; i < layout->count(); ++i) {
        auto* toolbutton = qobject_cast<QToolButton*>(layout->itemAt(i)->widget());
        if (toolbutton) {
            m_toolbarButtons.append(toolbutton);
            toolbutton->setFixedSize(buttonSize, buttonSize);
            toolbutton->setIconSize(QSize(iconSize, iconSize));
        }
    }

    m_overflowButton = new QToolButton(this);
    m_overflowButton->setText(QStringLiteral("..."));
    m_overflowButton->setToolTip(tr("Дополнительные действия"));
    m_overflowButton->setAutoRaise(true);
    m_overflowButton->setFixedSize(buttonSize, buttonSize);
    m_overflowButton->setVisible(false);
    auto* overflowMenu = new QMenu(this);
    m_overflowButton->setMenu(overflowMenu);
    m_overflowButton->setPopupMode(QToolButton::InstantPopup);
    layout->insertWidget(layout->count() - 1, m_overflowButton);

    for (QToolButton* button : m_toolbarButtons) {
        auto* action = overflowMenu->addAction(button->icon(), button->toolTip());
        action->setVisible(false);
        connect(action, &QAction::triggered, button, [button]() { button->click(); });
        m_overflowActions.append(action);
    }

    // ---------------------------------------------------------
    // @SECTION: сортировка слоев
    // ---------------------------------------------------------
    {
        QMenu* sortingMenu =
            new QMenu(this); // TODO: при первом запуске кнопка сортировать в обратном порядке не должна быть включена

        QAction* sortByAlphabetically = new QAction(tr("Сортирвать по алфавиту"));
        QAction* sortByTimestemp      = new QAction(tr("Сортирвать по времени"));
        QAction* sortOrderInverted    = new QAction(tr("Сортирвать в обратном порядке"));
        QAction* sortByNone           = new QAction(tr("Без сортировки"));

        sortByAlphabetically->setCheckable(true);
        sortByAlphabetically->setChecked(false);

        sortByTimestemp->setCheckable(true);
        sortByTimestemp->setChecked(false);

        sortOrderInverted->setCheckable(true);
        sortOrderInverted->setChecked(false);

        sortByNone->setChecked(true);
        sortByNone->setCheckable(true);

        QActionGroup* criteriaGroup = new QActionGroup(this);
        criteriaGroup->addAction(sortByAlphabetically);
        criteriaGroup->addAction(sortByTimestemp);
        criteriaGroup->addAction(sortByNone);
        criteriaGroup->setExclusive(true);

        sortingMenu->addAction(sortByAlphabetically);
        sortingMenu->addAction(sortByTimestemp);
        sortingMenu->addAction(sortByNone);
        sortingMenu->addSeparator();
        sortingMenu->addAction(sortOrderInverted);

        ui->toolButton_SortingLayers->setMenu(sortingMenu);

        connect(sortByAlphabetically, &QAction::triggered, this, [this, sortOrderInverted]() {
            sortOrderInverted->setEnabled(true);
            handleSortByAlphabetically(!sortOrderInverted->isChecked());
        });
        connect(sortByTimestemp, &QAction::triggered, this, [this, sortOrderInverted]() {
            sortOrderInverted->setEnabled(true);
            handleSortByTimestemp(!sortOrderInverted->isChecked());
        });
        connect(sortByNone, &QAction::triggered, this, [this, sortOrderInverted]() {
            sortOrderInverted->setEnabled(false);
            handleResetSortToDefault();
        });
        connect(sortOrderInverted, &QAction::triggered, this, [this, sortByAlphabetically, sortOrderInverted]() {
            if (sortByAlphabetically->isChecked()) {
                handleSortByAlphabetically(!sortOrderInverted->isChecked());
            } else {
                handleSortByTimestemp(!sortOrderInverted->isChecked());
            }

        });
    }
    // ---------------------------------------------------------
    // @SECTION: Добавление элемента
    // ---------------------------------------------------------
    {
        QMenu* addElementMenu = new QMenu(this);

        QAction* actionAddLayer      = new QAction(tr("Добавить слой (представление)"));
        QAction* actionImportFiles   = new QAction(tr("Импортировать файлы с данными"));
        QAction* actionAddExperiment = new QAction(tr("Импортировать эксперимент"));

        addElementMenu->addAction(actionAddLayer);
        addElementMenu->addAction(actionImportFiles);
        addElementMenu->addAction(actionAddExperiment);

        ui->toolButton_AddElement->setMenu(addElementMenu);
        connect(actionAddExperiment, &QAction::triggered, this, &LayerExplorerWidget::handleAddExperiment);
        connect(actionImportFiles,
                &QAction::triggered,
                this,
                &LayerExplorerWidget::handleImportFilesRequestFromLayerEditor);
        connect(actionAddLayer, &QAction::triggered, this, &LayerExplorerWidget::handleAddLayer);
    }
    // ---------------------------------------------------------
    // @SECTION: Управление видимостью элементов
    // ---------------------------------------------------------
    {
        QMenu* visibalityElementMenu = new QMenu(this);

        QAction* hideAllAction        = new QAction(tr("Скрыть все элементы"));
        QAction* showAllAction        = new QAction(tr("Показать все элементы"));
        QAction* hideSelectedAction   = new QAction(tr("Скрыть выбранные элементы"));
        QAction* showSelectedAction   = new QAction(tr("Показать выбранные элементы"));
        QAction* hideUnselectedAction = new QAction(tr("Скрыть невыбранные элементы"));

        visibalityElementMenu->addAction(hideAllAction);
        visibalityElementMenu->addAction(showAllAction);
        visibalityElementMenu->addAction(hideSelectedAction);
        visibalityElementMenu->addAction(showSelectedAction);
        visibalityElementMenu->addAction(hideUnselectedAction);

        ui->toolButton_VisibleElements->setMenu(visibalityElementMenu);

        connect(hideAllAction, &QAction::triggered, this, &LayerExplorerWidget::handleHideAll);
        connect(showAllAction, &QAction::triggered, this, &LayerExplorerWidget::handleShowAll);
        connect(hideSelectedAction, &QAction::triggered, this, &LayerExplorerWidget::handleHideSelected);
        connect(showSelectedAction, &QAction::triggered, this, &LayerExplorerWidget::handleShowSelected);
        connect(hideUnselectedAction, &QAction::triggered, this, &LayerExplorerWidget::handleHideUnselected);
    }
    // ---------------------------------------------------------
    // @SECTION: Управление фильтрацией слоев
    // ---------------------------------------------------------
    {
        QMenu* filterMenu = new QMenu(this);

        QActionGroup* showGroup = new QActionGroup(filterMenu);
        showGroup->setExclusive(true);

        QAction* showLoadedAction   = new QAction("Показывать только загруженные данные");
        QAction* showUnLoadedAction = new QAction("Показывать только незагруженные данные");
        QAction* showAll            = new QAction("Все");

        showLoadedAction->setCheckable(true);
        showUnLoadedAction->setCheckable(true);
        showAll->setCheckable(true);

        showGroup->addAction(showAll);
        showGroup->addAction(showLoadedAction);
        showGroup->addAction(showUnLoadedAction);

        filterMenu->addActions(showGroup->actions());

        showAll->setChecked(true);

        connect(showGroup,
                &QActionGroup::triggered,
                this,
                [this, showAll, showLoadedAction, showUnLoadedAction](QAction* action) {
                    if (action == showLoadedAction) {
                        handleShowLoadedLayers(action->isChecked());
                    } else if (action == showUnLoadedAction) {
                        handleShowUnloadedLayers(action->isChecked());
                    } else if (action == showAll) {
                        if (auto* proxy = qobject_cast<CustomSortProxyModel*>(ui->treeView_Layers->model()))
                            proxy->setDataLoadFilter(CustomSortProxyModel::DataLoadFilter::All);
                    }
                });
        ui->toolButton_Filter->setMenu(filterMenu);
    }
    {
        QMenu* regexFilterMenu = new QMenu(this);

        auto* expressionAction = new QWidgetAction(regexFilterMenu);
        auto* expressionWidget = new QWidget(regexFilterMenu);
        auto* expressionLayout = new QHBoxLayout(expressionWidget);
        expressionLayout->setContentsMargins(4, 2, 4, 2);

        m_filterExpressionEdit = new QLineEdit(expressionWidget);
        m_filterExpressionEdit->setPlaceholderText(tr("Регулярное выражение"));
        m_filterExpressionEdit->setMinimumWidth(210);
        m_filterExpressionEdit->setEnabled(false);

        auto* helpButton = new QToolButton(expressionWidget);
        helpButton->setText("?");
        helpButton->setToolTip(tr("Справка по регулярным выражениям"));

        expressionLayout->addWidget(m_filterExpressionEdit);
        expressionLayout->addWidget(helpButton);
        expressionAction->setDefaultWidget(expressionWidget);
        regexFilterMenu->addAction(expressionAction);

        ui->toolButton_FilterByEquation->setMenu(regexFilterMenu);
        connect(ui->toolButton_FilterByEquation,
                &QToolButton::toggled,
                this,
                &LayerExplorerWidget::handleFilterEquationToggled);
        connect(m_filterExpressionEdit,
                &QLineEdit::textChanged,
                this,
                &LayerExplorerWidget::handleFilterEquationLineChange);
        connect(helpButton, &QToolButton::clicked, this, [this, helpButton]() {
            QToolTip::showText(helpButton->mapToGlobal(QPoint(0, helpButton->height())),
                               tr("Регулярное выражение ищет совпадения в названиях элементов.\n"
                                  "Примеры:\n"
                                  "• gas — содержит «gas»\n"
                                  "• ^Layer: — начинается с «Layer:»\n"
                                  "• (gas|star) — gas или star\n"
                                  "• snap\\d+ — snap и одна или несколько цифр\n\n"
                                  "Шаблоны символов:\n"
                                  "• . — ровно один любой символ\n"
                                  "• G...14 — G, три любых символа, затем 14\n"
                                  "• .* — ноль или больше любых символов\n"
                                  "• G.*14 — G, любое число символов, затем 14\n"
                                  "• \\d — цифра; \\w — буква, цифра или _\n"
                                  "• [abc] — один символ: a, b или c\n"
                                  "• [^abc] — любой символ, кроме a, b и c\n\n"
                                  "Чтобы совпало всё название, используйте ^ в начале и $ в конце:\n"
                                  "^G...14$"),
                               helpButton);
        });
    }

    updateToolbarOverflow();
}

void LayerExplorerWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    updateToolbarOverflow();
}

void LayerExplorerWidget::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);

    // The constructor runs before the dock/layout has its final geometry.
    // Recalculate once after the first layout pass so the initial state uses
    // the actual width of the panel.
    QTimer::singleShot(0, this, [this]() { updateToolbarOverflow(); });
}

void LayerExplorerWidget::updateToolbarOverflow() {
    if (!m_overflowButton || m_toolbarButtons.isEmpty())
        return;

    auto* layout = ui->horizontalLayout_3;
    layout->activate();
    const int availableWidth = layout->geometry().width() - layout->contentsMargins().left() -
                               layout->contentsMargins().right();
    const int spacing = layout->spacing();
    const int buttonWidth = m_toolbarButtons.first()->minimumWidth();
    const int overflowWidth = m_overflowButton->minimumWidth();
    // Keep a relative reserve so the last visible button is never squeezed.
    // Both values follow the current DPI-scaled widget geometry.
    const int overflowSafetyMargin =
        qMax(buttonWidth / 2, qRound(static_cast<double>(availableWidth) * 0.15));

    int visibleCount = m_toolbarButtons.size();
    while (visibleCount > 0) {
        const bool needsOverflow = visibleCount < m_toolbarButtons.size();
        const int requiredWidth = visibleCount * buttonWidth +
                                  qMax(0, visibleCount - 1 + (needsOverflow ? 1 : 0)) * spacing +
                                  (needsOverflow ? overflowWidth : 0);
        if (requiredWidth + overflowSafetyMargin <= availableWidth)
            break;
        --visibleCount;
    }

    const bool hasOverflow = visibleCount < m_toolbarButtons.size();
    for (int i = 0; i < m_toolbarButtons.size(); ++i) {
        const bool visible = i < visibleCount;
        m_toolbarButtons.at(i)->setVisible(visible);
        m_overflowActions.at(i)->setVisible(!visible);
    }
    m_overflowButton->setVisible(hasOverflow);
    layout->invalidate();
    layout->activate();
}

void LayerExplorerWidget::setupFileExplorer() {
    // 1. Создаем готовую модель файловой системы
    QFileSystemModel* fileModel = new QFileSystemModel(this);

    // Указываем корневой путь (модель начнет асинхронно сканировать диск отсюда)
    // Для теста можно жестко зашить, а в будущем брать из настроек проекта
    m_root_path = QCoreApplication::applicationDirPath();
    // На всякий случай проверяем (хотя папка запуска обязана существовать)
    if (!QDir(m_root_path).exists()) {
        m_root_path = QDir::currentPath(); // Альтернативный вариант (рабочая директория)
    }
    fileModel->setRootPath(m_root_path);

    // 2. Настраиваем фильтр файлов (отображаем только нужные форматы)
    fileModel->setNameFilters(QStringList() << "*.bin" << "*.hdf5" << "*.csv" << "*.dat");
    // Если false -> файлы, не прошедшие фильтр, будут скрыты (а не просто задизейблены)
    fileModel->setNameFilterDisables(false);

    // По умолчанию модель показывает и папки. Если нужно скрыть скрытые/системные файлы:
    fileModel->setFilter(QDir::AllDirs | QDir::Files | QDir::NoDotAndDotDot);

    // 3. Связываем модель с отображением (QTreeView)
    ui->treeViewFiles->setModel(fileModel);

    // Важно: говорим TreeView отображать дерево именно с нашей корневой папки,
    // иначе он покажет весь компьютер (Мой компьютер, Диск C, Диск D и т.д.)
    ui->treeViewFiles->setRootIndex(fileModel->index(m_root_path));

    // 4. Тонкая настройка внешнего вида (Кастомизация под ваш интерфейс)
    // Скрываем ненужные колонки, если вам нужно только имя файла:
    ui->treeViewFiles->setColumnHidden(1, true); // Скрыть колонку "Размер"
    ui->treeViewFiles->setColumnHidden(2, true); // Скрыть колонку "Тип"
    ui->treeViewFiles->setColumnHidden(3, true); // Скрыть колонку "Дата изменения"

    // Растягиваем оставшуюся колонку с именем на всю ширину панели
    ui->treeViewFiles->header()->setSectionResizeMode(0, QHeaderView::Stretch);

    // Разрешаем раскрывать папки по клику
    ui->treeViewFiles->setAnimated(true);
    ui->treeViewFiles->setSortingEnabled(true);                     // Разрешаем сортировку по алфавиту
    ui->treeViewFiles->setContextMenuPolicy(Qt::CustomContextMenu); // Для будущего контекстного меню

    connect(ui->treeViewFiles,
            &QTreeView::customContextMenuRequested,
            this,
            &LayerExplorerWidget::handleShowCustomContextMenuForFile);
}

void LayerExplorerWidget::handleReadSchenmeChange(int index) {
    if (index < 0)
        return;
    m_currentVersion = static_cast<IO::ModelingProgrammVersion>(ui->comboBox_fileStructure->itemData(index).toInt());
}

void LayerExplorerWidget::handleStructureViewChange(int index) {
    if (!m_app || !m_app->dataTreeModel() || !ui->treeView_Layers) {
        return;
    }

    auto* treeModel = m_app->dataTreeModel();
    auto  mode      = static_cast<Models::DataTreeModel::TreeMode>(index);

    // 1. Переключаем режим внутри модели.
    // Модель сама вызовет beginResetModel/endResetModel, View обновится автоматически.
    treeModel->setTreeMode(mode);
    emit layerStructureChanged(mode);
    // 2. Управляем раскрытием дерева (Умный UX)
    // Запрашиваем актуальную модель у View (на случай, если используется QSortFilterProxyModel)
    auto* currentViewModel = ui->treeView_Layers->model();
    if (!currentViewModel) {
        return;
    }

    // Блокируем отрисовку на время массового изменения состояния веток
    ui->treeView_Layers->updatesEnabled(); // Альтернатива blockSignals для UI

    // Сначала сворачиваем всё, чтобы убрать артефакты от предыдущего режима
    ui->treeView_Layers->collapseAll();

    // Обходим дерево на нужную нам глубину (до 2-го уровня включительно)
    for (int i = 0; i < currentViewModel->rowCount(); ++i) {
        // Уровень 1: Эксперименты (раскрываем всегда)
        QModelIndex expIndex = currentViewModel->index(i, 0);
        ui->treeView_Layers->setExpanded(expIndex, true);

        // Уровень 2: Снапшоты или Группы компонент
        int childCount = currentViewModel->rowCount(expIndex);
        for (int j = 0; j < childCount; ++j) {
            QModelIndex childIndex = currentViewModel->index(j, 0, expIndex);

            // Раскрываем Снапшот во временном виде ИЛИ Группу (Газ/Звезды) в плоском виде
            ui->treeView_Layers->setExpanded(childIndex, true);

            // Ноды (файлы данных) и Слои внутри них остаются свернутыми!
        }
    }
    ui->treeView_Layers->setUpdatesEnabled(true);
}

void LayerExplorerWidget::handleFindLayerChange(const QString& line) {
    auto* proxy = qobject_cast<QSortFilterProxyModel*>(ui->treeView_Layers->model());
    if (!proxy)
        return;

    // 1. Принудительно отключаем фильтрацию самого дерева, чтобы оно оставалось полным
    proxy->setFilterFixedString("");

    // 2. Если строка пустая или слишком короткая — прячем окно
    if (line.trimmed().isEmpty()) {
        m_searchPopup->hide();
        return;
    }

    QAbstractItemModel* sourceModel = proxy->sourceModel();
    if (!sourceModel)
        return;

    m_searchPopup->clear();
    QList<QModelIndex> results;

    // 3. Запускаем рекурсивный поиск по ИСХОДНОЙ модели
    searchTreeRecursively(QModelIndex(), line, sourceModel, results);

    if (results.isEmpty()) {
        m_searchPopup->hide();
        return;
    }

    // 4. Наполняем QListWidget результатами
    for (const QModelIndex& idx : results) {
        // Формируем красивую строку пути, например: "Эксперимент 1 -> Снапшот -> Звезды"
        QString displayText = buildItemContextString(idx, sourceModel);

        QListWidgetItem* listItem = new QListWidgetItem(displayText);

        // ВАЖНО: Сохраняем QPersistentModelIndex внутри элемента списка.
        // Это безопасно сохранит ссылку на ноду дерева, даже если оно слегка изменится.
        listItem->setData(Qt::UserRole, QVariant::fromValue(QPersistentModelIndex(idx)));

        m_searchPopup->addItem(listItem);
    }

    // 5. Позиционируем окно ровно под QLineEdit и задаем ему такую же ширину
    QPoint pos = ui->lineEdit_findLayer->mapToGlobal(QPoint(0, ui->lineEdit_findLayer->height()));
    m_searchPopup->move(pos);
    m_searchPopup->setFixedWidth(ui->lineEdit_findLayer->width());

    // Ограничиваем высоту, если результатов слишком много (макс 10 видимых строк)
    int popupHeight = qMin(m_searchPopup->sizeHintForRow(0) * results.size() + 5, 200);
    m_searchPopup->setFixedHeight(popupHeight);

    m_searchPopup->show();
}

// --- Обработка клика по элементу во всплывающем окне ---
void LayerExplorerWidget::handleSearchResultClicked(QListWidgetItem* item) {
    if (!item)
        return;

    // Прячем меню
    m_searchPopup->hide();

    // Достаем сохраненный индекс исходной модели
    QVariant data = item->data(Qt::UserRole);
    if (!data.canConvert<QPersistentModelIndex>())
        return;

    QPersistentModelIndex persistentIdx = data.value<QPersistentModelIndex>();
    if (!persistentIdx.isValid())
        return;

    QModelIndex sourceIdx = persistentIdx; // Приводим к обычному индексу

    auto* proxy = qobject_cast<QSortFilterProxyModel*>(ui->treeView_Layers->model());
    if (!proxy)
        return;

    // Конвертируем индекс исходной модели в индекс прокси-модели (с учетом текущей сортировки дерева)
    QModelIndex proxyIdx = proxy->mapFromSource(sourceIdx);

    if (proxyIdx.isValid()) {
        // Прокручиваем к элементу (это автоматически раскроет все родительские папки!)
        ui->treeView_Layers->scrollTo(proxyIdx, QAbstractItemView::PositionAtCenter);

        // Выделяем строку
        ui->treeView_Layers->selectionModel()->select(proxyIdx,
                                                      QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);

        // Передаем фокус
        ui->treeView_Layers->setCurrentIndex(proxyIdx);
        ui->treeView_Layers->setFocus();
    }
}

// --- Сортировка внутри экспериментов по алфавиту ---
void LayerExplorerWidget::handleSortByAlphabetically(const bool direct) {
    // Определяем направление сортировки для Qt
    Qt::SortOrder order = direct ? Qt::AscendingOrder : Qt::DescendingOrder;

    sortTreeHierarchyInternal(
        ui->treeView_Layers,
        [](const QModelIndex& a, const QModelIndex& b) {
            // Компаратор теперь всегда работает ТОЛЬКО по возрастанию (<)
            return QString::compare(a.data(Qt::DisplayRole).toString(),
                                    b.data(Qt::DisplayRole).toString(),
                                    Qt::CaseInsensitive) < 0;
        },
        order);
}

// --- Сортировка внутри экспериментов по физическому моменту времени (Timestamp) ---
void LayerExplorerWidget::handleSortByTimestemp(const bool direct) {
    Qt::SortOrder order = direct ? Qt::AscendingOrder : Qt::DescendingOrder;

    sortTreeHierarchyInternal(
        ui->treeView_Layers,
        [](const QModelIndex& a, const QModelIndex& b) {
            double timeA = a.data(Models::DataTreeModel::CustomRoles::TimestampRole).toDouble();
            double timeB = b.data(Models::DataTreeModel::CustomRoles::TimestampRole).toDouble();

            // ЗАЩИТА: Если элементы имеют одинаковое время (например, слои внутри одной ноды),
            // сортируем их по исходному индексу строки, чтобы они не перемешивались случайно
            if (timeA == timeB) {
                return a.row() < b.row();
            }

            return timeA < timeB;
        },
        order);
}
// --- Сброс к хронологическому порядку ---
void LayerExplorerWidget::handleResetSortToDefault() {
    // Передаем nullptr, функция сама выключит сортировку
    sortTreeHierarchyInternal(ui->treeView_Layers, nullptr, Qt::AscendingOrder);
}

void LayerExplorerWidget::sortTreeHierarchyInternal(
    QTreeView*                                                  tree,
    std::function<bool(const QModelIndex&, const QModelIndex&)> comparator,
    Qt::SortOrder                                               order) { // Принимаем order
    if (!tree)
        return;

    auto* proxy = qobject_cast<CustomSortProxyModel*>(tree->model());
    if (!proxy)
        return;

    tree->setUpdatesEnabled(false);

    // Передаем лямбду в прокси (будет использована в lessThan)
    proxy->setComparator(comparator);

    if (!comparator) {
        // -1 отключает сортировку и возвращает исходный порядок sourceModel
        proxy->sort(-1);
    } else {
        // Передаем нужный порядок! Если order == DescendingOrder,
        // Qt сам перевернет результаты вашего компаратора.
        proxy->sort(0, order);
    }

    tree->setUpdatesEnabled(true);
}

void LayerExplorerWidget::handleShowCustomContexMenuForTreeViewElement(const QPoint& pos) {
    if (!ui || !ui->treeView_Layers) {
        return;
    }
    // 1. Получаем индекс элемента (прокси-индекс) под курсором мыши
    QModelIndex proxyIndex = ui->treeView_Layers->indexAt(pos);

    // Если кликнули в пустую область (не по элементу), можно либо выйти,
    // либо показать какое-то базовое меню (например, "Добавить эксперимент")
    if (!proxyIndex.isValid()) {
        qCWarning(LogUI) << "proxy index is invalid for position: " << pos;
        return;
    }
    auto*       proxy       = qobject_cast<QSortFilterProxyModel*>(ui->treeView_Layers->model());
    QModelIndex sourceIndex = proxy ? proxy->mapToSource(proxyIndex) : proxyIndex;
    auto*       item        = static_cast<Models::DataTreeItem*>(sourceIndex.internalPointer());
    if (!item) {
        return;
    }
    // 4. Создаем контекстное меню
    QMenu contextMenu(this);
    // 5. Вызываем соответствующий метод-помощник в зависимости от типа узла
    // Передаем в методы само меню (чтобы наполнить его action'ами) и sourceIndex (чтобы знать, для кого меню)
    switch (item->type()) {
        case Models::DataTreeItem::Experiment:
            showCustomContextMenuForExperimentInternal(&contextMenu, sourceIndex);
            break;
        case Models::DataTreeItem::Snapshot:
            showCustomContextMenuForSnapshotInternal(&contextMenu, sourceIndex);
            break;
        case Models::DataTreeItem::ComponentGroup:
            showCustomContextMenuForComponentGroupInternal(&contextMenu, sourceIndex);
            break;
        case Models::DataTreeItem::DataNode:
            showCustomContextMenuForDataNodeInternal(&contextMenu, sourceIndex);
            break;
        case Models::DataTreeItem::LayerItem:
            showCustomContextMenuForLayerInternal(&contextMenu, sourceIndex);
            break;
        default:
            break; // Для Root или неизвестных типов меню не показываем
    }
    if (!contextMenu.isEmpty()) {
        // Обязательно конвертируем локальные координаты QTreeView в глобальные координаты экрана
        contextMenu.exec(ui->treeView_Layers->viewport()->mapToGlobal(pos));
    }
}

void LayerExplorerWidget::showCustomContextMenuForExperimentInternal(QMenu* menu, const QModelIndex& index) {
    QUuid    experimentId           = index.data(Models::DataTreeModel::CustomRoles::IdRole).toUuid();
    QAction* deleteAction           = menu->addAction(tr("Удалить эксперимент"));
    QAction* setPhysicalScaleAction = menu->addAction(tr("Задать перевод в размерные величины"));

    connect(deleteAction, &QAction::triggered, this, [this, experimentId]() {
        emit removalObjectRequested(experimentId);
    });
    connect(setPhysicalScaleAction, &QAction::triggered, this, [this, experimentId]() {
        const auto experimentController = m_app->experimentController();
        const auto experiment = experimentController ? experimentController->getExperimentById(experimentId) : nullptr;
        if (!experiment) {
            QMessageBox::warning(this, tr("Внимание"), tr("Эксперимент с данным идентификатором не найден."));
            return;
        }

        QDialog dialog(this);
        dialog.setWindowTitle(tr("Перевод в размерные величины"));

        auto* formLayout    = new QFormLayout(&dialog);
        auto* kmSpinBox     = new QDoubleSpinBox(&dialog);
        auto* krSpinBox     = new QDoubleSpinBox(&dialog);
        auto* gammaBox      = new QDoubleSpinBox(&dialog);
        auto* gammaCheckBox = new QCheckBox(tr("Использовать gamma"), &dialog);
        auto* buttonBox     = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        auto* loadIniButton = new QPushButton(tr("Загрузить параметры из Ini файла"), &dialog);

        for (auto* spinBox : {kmSpinBox, krSpinBox, gammaBox}) {
            spinBox->setDecimals(8);
            spinBox->setMaximum(1.0e12);
        }
        kmSpinBox->setRange(std::numeric_limits<double>::min(), 1.0e12);
        krSpinBox->setRange(std::numeric_limits<double>::min(), 1.0e12);
        gammaBox->setRange(1.0 + 1.0e-8, 1.0e12);

        kmSpinBox->setValue(experiment->profile.Km);
        krSpinBox->setValue(experiment->profile.Kr);
        gammaBox->setValue(experiment->profile.gamma);
        gammaCheckBox->setChecked(experiment->profile.haveGamma);
        gammaBox->setEnabled(gammaCheckBox->isChecked());

        formLayout->addRow(tr("Km:"), kmSpinBox);
        formLayout->addRow(tr("Kr:"), krSpinBox);
        formLayout->addRow(gammaCheckBox, gammaBox);
        formLayout->addRow(loadIniButton);
        formLayout->addRow(buttonBox);

        connect(gammaCheckBox, &QCheckBox::toggled, gammaBox, &QDoubleSpinBox::setEnabled);
        connect(buttonBox, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        connect(
            loadIniButton,
            &QPushButton::clicked,
            &dialog,
            [this, kmSpinBox, krSpinBox, gammaBox, gammaCheckBox, &dialog]() {
                const QString iniFilePath = QFileDialog::getOpenFileName(&dialog,
                                                                         m_root_path,
                                                                         tr("Выберите INI-файл"),
                                                                         tr("INI files (*.ini)"));
                if (iniFilePath.isEmpty())
                    return;

                const auto importController = m_app ? m_app->importController() : nullptr;
                if (!importController) {
                    QMessageBox::warning(&dialog, tr("Ошибка чтения ini файла"), tr("Контроллер импорта недоступен."));
                    return;
                }

                const auto res = importController->importIniFile(iniFilePath);
                if (!res.has_value()) {
                    const auto status = res.error();
                    qCWarning(LogIO) << "Unable to read INI file" << iniFilePath
                                     << "; ReadStatus:" << static_cast<int>(status);
                    QMessageBox::warning(
                        &dialog,
                        tr("Ошибка чтения ini файла"),
                        tr("Не удалось прочитать файл. Код ошибки: %1.").arg(static_cast<int>(status)));
                    return;
                }

                const auto& profile = res.value();
                kmSpinBox->setValue(profile.Km);
                krSpinBox->setValue(profile.Kr);
                gammaBox->setValue(profile.gamma);
                gammaCheckBox->setChecked(profile.haveGamma);
            });
        if (dialog.exec() != QDialog::Accepted) {
            return;
        }

        Physics::PhysicalUnitsProfile profile;
        profile.Km        = kmSpinBox->value();
        profile.Kr        = krSpinBox->value();
        profile.gamma     = gammaBox->value();
        profile.haveGamma = gammaCheckBox->isChecked();
        if (!experimentController || !experimentController->updatePhysicalUnits(experimentId, profile)) {
            QMessageBox::warning(this, tr("Внимание"), tr("Не удалось сохранить параметры эксперимента."));
        }
    });

    auto mode = static_cast<Models::DataTreeModel::TreeMode>(ui->comboBox_structureView->currentIndex());
    if (mode == Models::DataTreeModel::TreeMode::SnapShotView) {
        QAction* selectForVisualizeAction = menu->addAction(tr("Выбрать для исследования"));
        connect(selectForVisualizeAction, &QAction::triggered, this, [this, experimentId]() {
            emit targetVisualiseExperimentChanged(experimentId);
        });
    }
}
void LayerExplorerWidget::showCustomContextMenuForSnapshotInternal(QMenu* menu, const QModelIndex& index) {
    QUuid snapshotId = index.data(Models::DataTreeModel::CustomRoles::IdRole).toUuid();

    QAction* completeForTimeSliderAction = menu->addAction(tr("Применить для плеера кадров"));
    QAction* deleteAction                = menu->addAction(tr("Удалить снимок"));

    connect(deleteAction, &QAction::triggered, this, [this, snapshotId]() { emit removalObjectRequested(snapshotId); });
    connect(completeForTimeSliderAction, &QAction::triggered, this, [this, snapshotId] {
        emit snapshotCompleteForTimeSlider(snapshotId);
    });
}
void LayerExplorerWidget::showCustomContextMenuForDataNodeInternal(QMenu* menu, const QModelIndex& index) {
    QUuid    dataNodeId     = index.data(Models::DataTreeModel::CustomRoles::IdRole).toUuid();
    QAction* addLayerAction = menu->addAction(tr("Добавить слой"));
    QAction* loadDataAction = menu->addAction(tr("Загрузить данные"));
    QAction* deleteAction   = menu->addAction(tr("Удалить компоненту"));

    connect(deleteAction, &QAction::triggered, this, [this, dataNodeId]() { emit removalObjectRequested(dataNodeId); });
    connect(loadDataAction, &QAction::triggered, this, [this, dataNodeId]() {
        emit nodeSelectionActivated(dataNodeId);
    });
    connect(addLayerAction, &QAction::triggered, this, [this, dataNodeId]() {
        const auto layerController = m_app->layerController();
        if (layerController)
            layerController->createDefaultLayers(dataNodeId);
    });
}
void LayerExplorerWidget::showCustomContextMenuForComponentGroupInternal(QMenu* menu, const QModelIndex& index) {
    QUuid componentId = index.data(Models::DataTreeModel::CustomRoles::IdRole).toUuid();
}

void LayerExplorerWidget::showCustomContextMenuForLayerInternal(QMenu* menu, const QModelIndex& index) {
    // Получаем UUID конкретного слоя
    QUuid layerId = index.data(Models::DataTreeModel::CustomRoles::IdRole).toUuid();

    // Создаем Action
    QAction* deleteAction = menu->addAction(tr("Удалить слой"));
    menu->addSeparator();
    QAction* renameAction = menu->addAction(tr("Переименовать"));

    connect(renameAction, &QAction::triggered, this, [this, index]() { ui->treeView_Layers->edit(index); });

    // Подключаем логику удаления
    connect(deleteAction, &QAction::triggered, this, [this, layerId]() {
        // Здесь обращаемся к вашему LayerManager для удаления
        emit removalLayerRequested(layerId);
    });
}

void LayerExplorerWidget::handleAddLayer() {
    // 1. Проверяем инициализацию ядра и представления дерева слоев
    if (!m_app || !ui || !ui->treeView_Layers) {
        return;
    }

    // 2. Получаем текущий выделенный индекс из представления (это индекс прокси-модели)
    QModelIndex proxyIndex = ui->treeView_Layers->currentIndex();
    if (!proxyIndex.isValid()) {
        QMessageBox::information(this,
                                 tr("Внимание"),
                                 tr("Чтобы создать представление данных выберите их в проводнике слоев"));
        // Если ничего не выбрано, выходим
        return;
    }

    // 3. Преобразуем прокси-индекс в индекс оригинальной DataTreeModel
    auto*       proxy       = qobject_cast<QSortFilterProxyModel*>(ui->treeView_Layers->model());
    QModelIndex sourceIndex = proxy ? proxy->mapToSource(proxyIndex) : proxyIndex;

    // 4. Извлекаем UUID ноды данных, используя вашу кастомную роль
    QUuid nodeId = sourceIndex.data(Models::DataTreeModel::CustomRoles::IdRole).toUuid();
    if (nodeId.isNull()) {
        // Кликнули по элементу, у которого нет UUID (например, по пустой группе или корню)
        return;
    }

    const auto layerController = m_app->layerController();
    if (layerController)
        layerController->createDefaultLayers(nodeId);
}

void LayerExplorerWidget::handleImportFilesRequestFromLayerEditor() {
    auto result = selectExperimentDialogInternal();
    if (!result.has_value()) {
        return;
    }

    // 1. Создаем объект диалога вместо вызова статического метода
    QFileDialog dialog(this,
                       tr("Выберите файлы с данными"),
                       m_root_path,
                       tr("Файлы симуляции (*.bin *.hdf5 *.csv);;Все файлы (*.*)"));

    // 2. Настраиваем режим выбора нескольких существующих файлов
    dialog.setFileMode(QFileDialog::ExistingFiles);

    // 3. Запускаем диалог в модальном режиме
    if (dialog.exec() == QDialog::Accepted) {
        // Пользователь нажал "Открыть" и выбрал файлы
        QStringList filePaths = dialog.selectedFiles();
        if (!filePaths.isEmpty()) {
            selectAndImportFilesInternal(result.value(), filePaths);
        }
    }
    // Пользователь закрыл окно или нажал "Отмена"
    // Получаем путь к папке, в которой он находился в этот момент:
    QString lastDirectory = dialog.directory().absolutePath();
    qCDebug(LogUI) << "Пользователь отменил выбор, но находился в папке:" << lastDirectory;
    m_root_path = lastDirectory;
}

void LayerExplorerWidget::handleImportFileRequestFromFileExplorer() {
    QModelIndex currentIndex = ui->treeViewFiles->currentIndex();
    if (!currentIndex.isValid()) {
        QMessageBox::information(this, tr("Внимание"), tr("Пожалуйста, выберите файл для импорта"));
        return;
    }

    QString filePath = currentIndex.data(QFileSystemModel::FilePathRole).toString();
    if (filePath.isEmpty()) {
        qCWarning(LogUI) << "Selected File path is empty.";
        return;
    }

    auto* importController = m_app->importController();
    if (!importController) {
        qCCritical(LogUI) << "ImportController pointer is unavailable";
        return;
    }
    auto existingNodeId_opt = importController->getNodeIdByFilePath(filePath);
    if (existingNodeId_opt.has_value()) {
        emit nodeSelectionActivated(existingNodeId_opt.value());
        qCInfo(LogIO) << "Data file added at existing node" << existingNodeId_opt.value();
        return;
    }
    auto result = selectExperimentDialogInternal();
    if (result.has_value()) {
        selectAndImportFilesInternal(result.value(), {filePath});
    }
}

std::optional<SelectExperimentDialogResult> LayerExplorerWidget::selectExperimentDialogInternal() {
    auto experiments = m_app->experimentController()->getExperiments(); // Получаем список экспериментов из контроллера

    SelectExperimentDialog dialog(experiments, this);
    if (dialog.exec() != QDialog::Accepted) {
        return std::nullopt; // Пользователь отменил выбор
    }
    auto result = dialog.getResult();
    return result;
}

void LayerExplorerWidget::selectAndImportFilesInternal(const SelectExperimentDialogResult& result,
                                                       const QStringList&                  filePaths) {
    if (filePaths.isEmpty())
        return;

    if (result.isNewExperiment) {
        m_app->importController()->importExperiment(filePaths, result.newExperimentName, m_currentVersion);
    } else {
        m_app->importController()->importFiles(filePaths, m_currentVersion, result.exisitingExperimentId);
    }
}

void LayerExplorerWidget::handleAddExperiment() {
    QFileDialog dialog(this, tr("Выберите папку эксперимента"), m_root_path);
    dialog.setFileMode(QFileDialog::Directory);
    dialog.setOption(QFileDialog::ShowDirsOnly, true);

    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty())
        return;

    const QString dirPath = dialog.selectedFiles().first();
    m_root_path           = dialog.directory().absolutePath();

    if (m_app && m_app->importController()) {
        m_app->importController()->importExperiment(dirPath, m_currentVersion);
    }
}

void LayerExplorerWidget::handleRemoveElement() {
    QList<SelectedItem> ids = getSelectedIds();
    for (auto item : ids) {
        // Делегируем удаление через сигналы, удалит ноду из ObjectRegistry
        emit removalObjectRequested(item.id); // TODO не удалит несколько выделенных слоев
    }
}

void LayerExplorerWidget::handleNodeSelected() {
    QList<SelectedItem> selectedIds = getSelectedIds();
    // Оповещаем мир о массовом изменении
    emit selectionChanged(selectedIds);
}

// ---------------------------------------------------------
// @SECTION: Редактор слоев - Видимость слоев
// ---------------------------------------------------------

void LayerExplorerWidget::handleHideAll() {
    if (!m_treeModel)
        return;
    setCheckStateRecursiveInternal(QModelIndex(), Qt::Unchecked);
}

void LayerExplorerWidget::handleShowAll() {
    if (!m_treeModel)
        return;
    setCheckStateRecursiveInternal(QModelIndex(), Qt::Checked);
}

void LayerExplorerWidget::handleHideSelected() {
    if (!m_treeModel || !ui || !ui->treeView_Layers)
        return;
    auto* viewModel = ui->treeView_Layers->model();
    if (!viewModel || !ui->treeView_Layers->selectionModel())
        return;
    auto*                 proxyModel      = qobject_cast<QSortFilterProxyModel*>(viewModel);
    const QModelIndexList selectedIndexes = ui->treeView_Layers->selectionModel()->selectedRows(0);
    for (const QModelIndex& selectedIndex : selectedIndexes) {
        const QModelIndex sourceIndex = proxyModel ? proxyModel->mapToSource(selectedIndex) : selectedIndex;

        // Гасим выбранный элемент и всё, что находится внутри него
        setCheckStateRecursiveInternal(sourceIndex, Qt::Unchecked);
    }
}

void LayerExplorerWidget::handleShowSelected() {
    if (!m_treeModel || !ui || !ui->treeView_Layers)
        return;
    auto* viewModel = ui->treeView_Layers->model();
    if (!viewModel || !ui->treeView_Layers->selectionModel())
        return;
    auto*                 proxyModel      = qobject_cast<QSortFilterProxyModel*>(viewModel);
    const QModelIndexList selectedIndexes = ui->treeView_Layers->selectionModel()->selectedRows(0);
    for (const QModelIndex& selectedIndex : selectedIndexes) {
        const QModelIndex sourceIndex = proxyModel ? proxyModel->mapToSource(selectedIndex) : selectedIndex;

        setCheckStateRecursiveInternal(sourceIndex, Qt::Checked);
    }
}
void LayerExplorerWidget::handleHideUnselected() {
    if (!m_treeModel || !ui || !ui->treeView_Layers)
        return;

    auto* viewModel = ui->treeView_Layers->model();
    if (!viewModel || !ui->treeView_Layers->selectionModel())
        return;
    auto* proxyModel = qobject_cast<QSortFilterProxyModel*>(viewModel);

    // Собираем выбранные строки и переводим их в индексы исходной модели.
    const QModelIndexList selectedIndexes = ui->treeView_Layers->selectionModel()->selectedRows(0);

    QSet<QModelIndex> selectedSourceIndexes;
    for (const QModelIndex& selectedIndex : selectedIndexes) {
        selectedSourceIndexes.insert(proxyModel ? proxyModel->mapToSource(selectedIndex) : selectedIndex);
    }

    setCheckStateUnselectedRecursiveInternal(QModelIndex(), selectedSourceIndexes, Qt::Unchecked);
}

// ---------------------------------------------------------
// @SECTION: Редактор слоев - Фильтры слоев
// ---------------------------------------------------------
void LayerExplorerWidget::handleShowLoadedLayers(const bool isChecked) {
    auto* proxy = qobject_cast<CustomSortProxyModel*>(ui->treeView_Layers->model());
    if (!proxy)
        return;

    proxy->setDataLoadFilter(isChecked ? CustomSortProxyModel::DataLoadFilter::Loaded
                                       : CustomSortProxyModel::DataLoadFilter::All);
}
void LayerExplorerWidget::handleShowUnloadedLayers(const bool isChecked) {
    auto* proxy = qobject_cast<CustomSortProxyModel*>(ui->treeView_Layers->model());
    if (!proxy)
        return;

    proxy->setDataLoadFilter(isChecked ? CustomSortProxyModel::DataLoadFilter::Unloaded
                                       : CustomSortProxyModel::DataLoadFilter::All);
}
void LayerExplorerWidget::handleFilterEquationToggled(const bool isChecked) {
    auto* proxy = qobject_cast<CustomSortProxyModel*>(ui->treeView_Layers->model());
    if (!proxy)
        return;

    m_filterExpressionEdit->setEnabled(isChecked);
    const QRegularExpression expression(m_filterExpressionEdit->text(), QRegularExpression::CaseInsensitiveOption);
    proxy->setRegularExpressionFilterEnabled(isChecked && !m_filterExpressionEdit->text().isEmpty() && expression.isValid());
}
void LayerExplorerWidget::handleFilterEquationLineChange(const QString& line) {
    const QRegularExpression expression(line, QRegularExpression::CaseInsensitiveOption);
    if (!expression.isValid()) {
        m_filterExpressionEdit->setStyleSheet("QLineEdit { border: 1px solid red; }");
        m_filterExpressionEdit->setToolTip(expression.errorString());
        return;
    }

    m_filterExpressionEdit->setStyleSheet({});
    m_filterExpressionEdit->setToolTip({});

    auto* proxy = qobject_cast<CustomSortProxyModel*>(ui->treeView_Layers->model());
    if (!proxy)
        return;

    proxy->setRegularExpressionFilter(expression);
    proxy->setRegularExpressionFilterEnabled(ui->toolButton_FilterByEquation->isChecked() && !line.isEmpty());
}
// ---------------------------------------------------------
// @SECTION: Управление структурой
// ---------------------------------------------------------
void LayerExplorerWidget::handleExpandAll() {
    ui->treeView_Layers->expandAll();
}

void LayerExplorerWidget::handleCollapseAll() {
    ui->treeView_Layers->collapseAll();
}

void LayerExplorerWidget::handleCollapseAllFiles() {
    ui->treeViewFiles->collapseAll();
}

// ---------------------------------------------------------
// @SECTION: Проводник файлов
// ---------------------------------------------------------
void LayerExplorerWidget::handleRootPathChange(const QString& line) {
    QDir dir(line);
    if (dir.exists()) {
        m_root_path = line;
        if (auto* model = qobject_cast<QFileSystemModel*>(ui->treeViewFiles->model())) {
            ui->treeViewFiles->setRootIndex(model->index(m_root_path));
        }
    }
}
void LayerExplorerWidget::handleFindFile(const QString& line) {
    if (auto* model = qobject_cast<QFileSystemModel*>(ui->treeViewFiles->model())) {
        QStringList filters;
        if (line.isEmpty()) {
            // Возвращаем исходные фильтры
            filters << "*.bin" << "*.hdf5" << "*.csv" << "*.dat";
        } else {
            // Добавляем wildcard для поиска по подстроке
            filters << QString("*%1*").arg(line);
        }
        model->setNameFilters(filters);
    }
}
// ---------------------------------------------------------
// @SECTION: Дополнительные методы
// ---------------------------------------------------------

void LayerExplorerWidget::setCheckStateRecursiveInternal(const QModelIndex& parentIndex, Qt::CheckState state) {
    if (!m_treeModel)
        return;

    if (parentIndex.isValid()) {
        m_treeModel->setData(parentIndex, state, Qt::CheckStateRole);
    }

    int rows = m_treeModel->rowCount(parentIndex);
    for (int i = 0; i < rows; ++i) {
        QModelIndex childIndex = m_treeModel->index(i, 0, parentIndex);
        // Рекурсивно для всех детей
        setCheckStateRecursiveInternal(childIndex, state);
    }
}
void LayerExplorerWidget::setCheckStateUnselectedRecursiveInternal(const QModelIndex&       parentIndex,
                                                                   const QSet<QModelIndex>& selectedSourceIndexes,
                                                                   Qt::CheckState           state) {
    if (!m_treeModel)
        return;

    int rows = m_treeModel->rowCount(parentIndex);
    for (int i = 0; i < rows; ++i) {
        QModelIndex currentIndex = m_treeModel->index(i, 0, parentIndex);

        // Если этого элемента НЕТ в списке выделенных — меняем его состояние
        if (!selectedSourceIndexes.contains(currentIndex)) {
            m_treeModel->setData(currentIndex, state, Qt::CheckStateRole);
        }

        // Идем глубже по дереву (даже если родитель выделен, его дети могут быть не выделены)
        if (m_treeModel->hasChildren(currentIndex)) {
            setCheckStateUnselectedRecursiveInternal(currentIndex, selectedSourceIndexes, state);
        }
    }
}

void LayerExplorerWidget::handleShowCustomContextMenuForFile(const QPoint& pos) {
    // получаем индекс из модели файлов по позиции курсора
    QModelIndex index = ui->treeViewFiles->indexAt(pos);

    if (!index.isValid())
        return;

    // проверяем, что выбранный элемент это файл а не папка
    auto* model = qobject_cast<QFileSystemModel*>(ui->treeViewFiles->model());

    if (!model)
        return;

    if (model->isDir(index))
        return;

    QMenu    contextMenu(this);
    QAction* actionImport = contextMenu.addAction(tr("Загрузить файл"));
    connect(actionImport, &QAction::triggered, this, &LayerExplorerWidget::handleImportFileRequestFromFileExplorer);
    contextMenu.exec(ui->treeViewFiles->viewport()->mapToGlobal(pos));
}
// --- Рекурсивный поиск по всему дереву ---
void LayerExplorerWidget::searchTreeRecursively(const QModelIndex&  parent,
                                                const QString&      text,
                                                QAbstractItemModel* model,
                                                QList<QModelIndex>& results) {
    int rows = model->rowCount(parent);
    for (int i = 0; i < rows; ++i) {
        // Проверяем только 0-ю колонку (NameColumn), где лежит текст
        QModelIndex idx  = model->index(i, 0, parent);
        QString     name = idx.data(Qt::DisplayRole).toString();

        if (name.contains(text, Qt::CaseInsensitive)) {
            results.append(idx);
        }

        // Если у узла есть дети — идем вглубь
        if (model->hasChildren(idx)) {
            searchTreeRecursively(idx, text, model, results);
        }
    }
}

// --- Построение контекстной строки (пути) для плоского списка ---
QString LayerExplorerWidget::buildItemContextString(const QModelIndex& index, QAbstractItemModel* model) {
    Q_UNUSED(model);
    QStringList path;
    QModelIndex curr = index;

    // Поднимаемся от найденного элемента вверх до корня
    while (curr.isValid()) {
        path.prepend(curr.data(Qt::DisplayRole).toString());
        curr = curr.parent();
    }

    // Результат будет выглядеть как "Эксперимент 1 -> Снапшот (t=0) -> Gas"
    return path.join(" -> ");
}

} // namespace GViS::UI
#include "LayerExplorerWidget.moc"