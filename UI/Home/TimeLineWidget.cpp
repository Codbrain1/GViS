#include "TimeLineWidget.h"
#include "Common/Logger/Logger.h"
#include "Core/AppCore/ImportController.h"
#include "Core/AppCore/LayerController.h"
#include "Core/AppCore/VideoController.h"
#include "QAbstractItemView"
#include "ui_TimeLineWidget.h"
#include <QFontMetrics>
#include <QSignalBlocker>
#include <qloggingcategory.h>
#include <qtoolbutton.h>

namespace GViS::UI {

TimeLineWidget::TimeLineWidget(Core::AppCore* app, QWidget* parent)
    : QWidget(parent), ui(new Ui::TimeLineWidget), m_app(app) {
    ui->setupUi(this);

    updateSidePanelWidth();
    ui->label_Snapshot->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    ui->comboBox->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    ui->comboBox->setMinimumContentsLength(0);

    ui->toolButtonPrev->setAutoRepeat(true);
    ui->toolButtonPrev->setAutoRepeatDelay(400);
    ui->toolButtonPrev->setAutoRepeatInterval(100);
    ui->toolButtonNext->setAutoRepeat(true);
    ui->toolButtonNext->setAutoRepeatDelay(400);
    ui->toolButtonNext->setAutoRepeatInterval(100);

    const int textHeight = QFontMetrics(ui->toolButtonPrev->font()).height();
    const int buttonSize = qBound(22, textHeight + 8, 34);
    const int iconSize = qBound(12, textHeight, 20);
    const int layoutSpacing = qMax(2, textHeight / 5);
    const int layoutMargin = qMax(4, textHeight / 3);

    for (QToolButton* button : {ui->toolButtonPrev, ui->toolButtonNext}) {
        button->setMinimumSize(buttonSize, buttonSize);
        button->setMaximumSize(buttonSize, buttonSize);
        button->setIconSize(QSize(iconSize, iconSize));
    }
    ui->horizontalLayout_2->setContentsMargins(layoutMargin,
                                               layoutMargin,
                                               layoutMargin,
                                               layoutMargin);
    ui->horizontalLayout_2->setSpacing(layoutSpacing);

    ui->TimeSlider->setMinimumWidth(60);
    ui->TimeSlider->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    // Правильные индексы для 4 элементов в horizontalLayout_2:
    // 0: toolButtonPrev, 1: TimeSlider, 2: toolButtonNext, 3: verticalLayout
    ui->horizontalLayout_2->setStretch(0, 0);
    ui->horizontalLayout_2->setStretch(1, 1);
    ui->horizontalLayout_2->setStretch(2, 0);
    ui->horizontalLayout_2->setStretch(3, 0);

    connect(m_app->videoController(),
            &GViS::Core::Controllers::VideoController::snapshotsListSizeChanged,
            this,
            &TimeLineWidget::handleSnapshotsListChangeSize);
    connect(m_app->videoController(),
            &GViS::Core::Controllers::VideoController::restoredSnapshotIndexChanged,
            this,
            [this](int index) {
                const QSignalBlocker blocker(ui->TimeSlider);
                ui->TimeSlider->setValue(index);
                setTextTimeLabelTextInternal();
            });
    connect(this,
            &TimeLineWidget::currentTimeStampValueChanged,
            m_app->videoController(),
            &GViS::Core::Controllers::VideoController::handleActivateVisualizeSnapshot);
    // 1. Обработка изменения значения (перетаскивание или программный ввод)
    connect(ui->TimeSlider,
            &QSlider::valueChanged,
            this,
            &TimeLineWidget::handleTimeSliderChangeValue); // TODO: транслировать сигнал qt на собственный
                                                           // сигнал класса

    connect(ui->toolButtonPrev, &QToolButton::clicked, this, &TimeLineWidget::handleToolButtonPrev_clicked);
    connect(ui->toolButtonNext, &QToolButton::clicked, this, &TimeLineWidget::handleToolButtonNext_clicked);
    connect(m_app->videoController(),
            &GViS::Core::Controllers::VideoController::changedEtalonLayer,
            this,
            &TimeLineWidget::handleChangeEtalonSnapshot);

    connect(ui->comboBox, &QComboBox::activated, this, [this](int index) {
        if (index < 0)
            return;

        QUuid selectedLayerId = ui->comboBox->itemData(index).toUuid();
        emit  editLayerProperty(selectedLayerId);
    });
    // connect(ui->toolButtonEditLayerSettings,
    //         &QToolButton::clicked,
    //         this,
    //         &TimeLineWidget::handleToolButtonEditLayerSettings);
}

// =========== Кнопки смены кадров ===========
void TimeLineWidget::handleToolButtonPrev_clicked() {
    int currentValue = ui->TimeSlider->value();
    if (currentValue > ui->TimeSlider->minimum()) {
        ui->TimeSlider->setValue(currentValue - ui->TimeSlider->singleStep());
    }
}

void TimeLineWidget::handleToolButtonNext_clicked() {
    int currentValue = ui->TimeSlider->value();
    if (currentValue < ui->TimeSlider->maximum()) {
        ui->TimeSlider->setValue(currentValue + ui->TimeSlider->singleStep());
    }
}

// =========== Изменение значения слайдера (перетаскивание) ===========
void TimeLineWidget::handleTimeSliderChangeValue(int value) {
    setTextTimeLabelTextInternal();
    emit currentTimeStampValueChanged(value);
}

// =========== Изменение диапазона слайдера ===========
void TimeLineWidget::handleSnapshotsListChangeSize(int size) {
    const QSignalBlocker blocker(ui->TimeSlider);
    if (size < 0) {
        ui->TimeSlider->setEnabled(false);
        ui->TimeSlider->setRange(0, 0);
        ui->TimeSlider->setValue(0);
        ui->label_Snapshot->setStyleSheet("QLabel {color: red;}");
        qCWarning(LogUI) << "unexpected size for slider: " << size;
        return;
    }

    ui->TimeSlider->setEnabled(true);
    ui->TimeSlider->setRange(1, size);
    ui->TimeSlider->setSingleStep(1);
    ui->TimeSlider->setPageStep(qMax(1, size / 10));
    ui->TimeSlider->setValue(1);
    setTextTimeLabelTextInternal();
}
void TimeLineWidget::handleToolButtonEditLayerSettings() {
}
// =========== Внутренние методы ===========
void TimeLineWidget::setTextTimeLabelTextInternal() {
    // ЗАЩИТА ОТ ВЫЛЕТОВ (Обязательно!)
    if (!m_app || !m_app->importController())
        return;

    int    value     = ui->TimeSlider->value();
    double timestamp = m_app->videoController()->getSnapshotTimeByIndex(value - 1);

    QString snapshotString =
        QString(tr("Снимок: %1/%2 (T=%3 млн лет)")).arg(value).arg(ui->TimeSlider->maximum()).arg(timestamp);
    ui->label_Snapshot->setText(snapshotString);
}

void TimeLineWidget::updateSidePanelWidth() {
    const QString maxSnapshotText = tr("Снимок: %1/%2 (T=%3 млн лет)")
                                        .arg(QString(6, QLatin1Char('8')))
                                        .arg(QString(6, QLatin1Char('8')))
                                        .arg(QString(10, QLatin1Char('8')));
    const int textWidth = QFontMetrics(ui->label_Snapshot->font())
                              .horizontalAdvance(maxSnapshotText) + 16;
    const int sideWidth = qMax(180, textWidth);

    ui->label_Snapshot->setMinimumWidth(sideWidth);
    ui->label_Snapshot->setMaximumWidth(sideWidth);
    ui->comboBox->setMinimumWidth(sideWidth);
    ui->comboBox->setMaximumWidth(sideWidth);
    ui->verticalLayout->setSizeConstraint(QLayout::SetDefaultConstraint);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}
void TimeLineWidget::handleChangeEtalonSnapshot(const QList<QUuid>& list) {
    layerList = list;
    ui->comboBox->clear();
    for (const QUuid& id : layerList) {
        // Получаем красивое имя слоя из вашего менеджера по его UUID
        auto layer = m_app->layerController()->getLayerById(id);
        if (!layer)
            return;
        QString layerName = layer->name();
        // Передаем имя и прикрепляем к этому пункту скрытый UUID
        ui->comboBox->addItem(layerName, id);
    }
}
TimeLineWidget::~TimeLineWidget() {
    delete ui;
}

} // namespace GViS::UI