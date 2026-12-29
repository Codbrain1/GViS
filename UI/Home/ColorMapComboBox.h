#pragma once
#include <QComboBox>
#include <QPushButton>
#include <QString>
#include <QVBoxLayout>
#include <qcombobox.h>
#include <qobject.h>
#include <qpushbutton.h>
#include <qtmetamacros.h>
#include <qwidget.h>

namespace GViS::UI {
class ColorMapComboBox : public QComboBox {
    Q_OBJECT
  public:
    explicit ColorMapComboBox(QWidget* parent = nullptr);
    void setShowCurrentPaletteInHeader(bool show);
    void setHeaderText(const QString& text);
  signals:
    void newButtonClicked();
    void editButtonClicked();

  protected:
    void paintEvent(QPaintEvent* event) override;
    void showPopup() override;
    bool eventFilter(QObject* obj, QEvent* event) override;

  private:
    void updateHeaderLineEditGeometry();

    QPushButton* m_newButton  = nullptr;
    QPushButton* m_editButton = nullptr;
    bool         m_showCurrentPaletteInHeader = true;
    QString      m_headerText;
};
} // namespace GViS::UI