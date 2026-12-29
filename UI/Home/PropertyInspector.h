#pragma once
#include "ColorMapComboBox.h"
#include "Core/AppCore/AppCore.h"
#include "Models/DataTreeModel/DataTreeModel.h"
#include <QMainWindow>
#include <QObject>
#include <QPushButton>
#include <QWidget>
#include <qcontainerfwd.h>
#include <qdockwidget.h>
#include <qfiledialog.h>
#include <qfileinfo.h>
#include <qmainwindow.h>
#include <qobject.h>
#include <qpushbutton.h>
#include <qtmetamacros.h>

QT_BEGIN_NAMESPACE
namespace Ui {
class PropertyInspector;

}
QT_END_NAMESPACE

namespace GViS::UI {
class SettingsEditorWidget;
class PropertyInspector : public QWidget {
    Q_OBJECT
  public:
    explicit PropertyInspector(GViS::Core::AppCore* app, QWidget* parent = nullptr);
    ~PropertyInspector();
    void setCurrentElement(const QUuid& id, Models::DataTreeItem::Type type);
    ColorMapComboBox* createPaletteToolBarControl(QWidget* parent);
  private slots:
    // Слот для комбобокса палитр
    void handlePaletteChange(int index);
    void handleCurrentVisualizeColumnChange(int index);

    // Слот для прозрачности (например, если есть слайдер)
    void handleCreateCustomPalete();
    void handleEditPalete();
    void handleColorMapAdded(const Visualize::ColorMap& map);
    // void handleColorCorrectionChange(double val);

  private:
    Ui::PropertyInspector* ui;
    QUuid                  m_currentNodeId;
    QUuid                  m_currentElementId;
    GViS::Core::AppCore*   m_app;
    SettingsEditorWidget*  m_dynamicEditor = nullptr;
    ColorMapComboBox*      m_toolBarColorMap = nullptr;
    bool                   m_toolBarHasLayer = false;
    QUuid                  m_toolBarSelectedPaletteId;
    void                   setupUiLogic();  // Начальное заполнение комбобоксов
    void                   updateWidgets(); // Синхронизация UI с данными ноды
    void                   populatePaletteCombo(ColorMapComboBox* combo);
    void                   handlePaletteChange(ColorMapComboBox* combo, int index);
    void                   handleCreateCustomPalete(ColorMapComboBox* combo);
    void                   handleEditPalete(ColorMapComboBox* combo);
};
} // namespace GViS::UI