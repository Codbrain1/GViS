#include "ColorMapComboBox.h"
#include <QAbstractItemView>
#include <QComboBox>
#include <QFrame>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QStylePainter>
#include <QTimer>
#include <qabstractitemmodel.h>
#include <qboxlayout.h>
#include <qcombobox.h>
#include <qframe.h>
#include <qmessagebox.h>
#include <qnamespace.h>
#include <qpushbutton.h>
#include <qwidget.h>

namespace GViS::UI {
ColorMapComboBox::ColorMapComboBox(QWidget* parent) : QComboBox(parent) {
    this->view()->setAutoScroll(false); // отключаем автоскролл, чтобы кнопка не уезжала при открытии меню
    this->view()->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    this->view()->viewport()->installEventFilter(this);
}
void ColorMapComboBox::setShowCurrentPaletteInHeader(bool show) {
    m_showCurrentPaletteInHeader = show;
    if (show && isEditable()) {
        setEditable(false);
    } else if (!show && !isEditable()) {
        setEditable(true);
        lineEdit()->setReadOnly(true);
        lineEdit()->installEventFilter(this);
    }
    if (!show && !m_headerText.isEmpty())
        setEditText(m_headerText);
    updateHeaderLineEditGeometry();
    update();
}
void ColorMapComboBox::setHeaderText(const QString& text) {
    m_headerText = text;
    if (!m_showCurrentPaletteInHeader) {
        setEditText(m_headerText);
        updateHeaderLineEditGeometry();
    }
}
void ColorMapComboBox::updateHeaderLineEditGeometry() {
    if (!lineEdit()) return;

    QStyleOptionComboBox option;
    initStyleOption(&option);
    if (m_showCurrentPaletteInHeader) {
        const QRect editRect = style()->subControlRect(
            QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxEditField, this);
        lineEdit()->setGeometry(editRect);
        lineEdit()->setTextMargins(iconSize().width() + 4, 0, 0, 0);
        return;
    }

    const QRect arrowRect = style()->subControlRect(
        QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxArrow, this);
    const int right = arrowRect.isValid() ? arrowRect.left() : width();
    lineEdit()->setGeometry(2, 2, qMax(0, right - 4), qMax(0, height() - 4));
    lineEdit()->setTextMargins(0, 0, 0, 0);
}
void ColorMapComboBox::paintEvent(QPaintEvent* event) {
    if (m_showCurrentPaletteInHeader) {
        QComboBox::paintEvent(event);
        return;
    }

    Q_UNUSED(event);
    QStyleOptionComboBox option;
    initStyleOption(&option);
    option.currentIcon = QIcon();
    option.iconSize = QSize(0, 0);

    QStylePainter painter(this);
    painter.drawComplexControl(QStyle::CC_ComboBox, option);
    if (!isEditable())
        painter.drawControl(QStyle::CE_ComboBoxLabel, option);
}
void ColorMapComboBox::showPopup() {
    QComboBox::showPopup();
    QWidget* popup = this->view()->window(); // получение контейнера выпадающего окна
    if (!m_newButton || !m_editButton) {
        // настраиваем выравнивание на дне виджета
        QBoxLayout* existingLayout = qobject_cast<QBoxLayout*>(popup->layout());
        if (existingLayout) {
            // рисуем линию для отделения кнопки от пунктов меню
            QFrame* line = new QFrame(popup);
            line->setFrameShape(QFrame::HLine);
            line->setFrameShadow(QFrame::Sunken);

            QHBoxLayout* layout = new QHBoxLayout();
            layout->setContentsMargins(5, 5, 5, 5);

            m_newButton = new QPushButton("New", popup); // создаем кнопку
            m_newButton->setFlat(true);                  // убирает рамки
            m_newButton->setContentsMargins(5, 5, 5, 5);

            m_editButton = new QPushButton("Edit", popup);
            m_editButton->setFlat(true); // убирает рамки
            m_editButton->setContentsMargins(5, 5, 5, 5);

            layout->addWidget(m_newButton);
            layout->addWidget(m_editButton);

            existingLayout->addWidget(line);
            existingLayout->addLayout(layout);

            popup->setLayout(existingLayout);
            connect(m_newButton, &QPushButton::clicked, this, [this]() {
                this->hidePopup();
                emit newButtonClicked();
            });
            connect(m_editButton, &QPushButton::clicked, this, [this]() {
                this->hidePopup();
                emit editButtonClicked();
            });
        }
    }
}
bool ColorMapComboBox::eventFilter(QObject* obj, QEvent* event) {
    if (obj == static_cast<QObject*>(lineEdit()) &&
        event->type() == QEvent::MouseButtonPress) {
        showPopup();
        return true;
    }
    if (obj == this->view()->viewport()) {
        if (event->type() == QEvent::MouseButtonRelease) {
            auto        mouseEvent = static_cast<QMouseEvent*>(event);
            QModelIndex index      = this->view()->indexAt(mouseEvent->pos());
            if (index.isValid()) {
                // Клик по элементу списка, обрабатываем как обычно
                this->setCurrentIndex(index.row());
                emit activated(index.row());
                if (!m_showCurrentPaletteInHeader) {
                    QTimer::singleShot(0, this, [this]() {
                        if (!m_showCurrentPaletteInHeader && !m_headerText.isEmpty())
                            setEditText(m_headerText);
                        updateHeaderLineEditGeometry();
                        showPopup();
                    });
                } else {
                    hidePopup();
                }
                return true;
            }
        }
    }
    return QComboBox::eventFilter(obj, event);
}
} // namespace GViS::UI