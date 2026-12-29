#include "Core/AppCore/AppCore.h"
#include "Core/LogManager/LogManager.h"
#include <QApplication> //заголовок включающий основной графический класс приложения
#include <QApplication>
#include <QLocale> //заголовок включающий класс конвертации чисел и их строковых предсталений на различные языки
#include <QMainWindow>
#include <QPushButton>
#include <QSurfaceFormat>
#include <QTranslator> //заголовок класса для перевода на различные языки
#include <QVBoxLayout>
#include <QtGlobal>
#include <qloggingcategory.h>
#include <qmainwindow.h>
#include "Logger/Logger.h"
#include "UI/Home/MainWindow.h"

int main(int argc, char* argv[]) {
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    QApplication::setAttribute(Qt::AA_ShareOpenGLContexts, true);
    QApplication app(argc, argv); // создание экземпляра приложения
    app.setOrganizationName(QStringLiteral("GViS"));
    app.setApplicationName(QStringLiteral("GViS"));

    QSurfaceFormat fmt = QSurfaceFormat::defaultFormat();

    fmt.setAlphaBufferSize(16);
    fmt.setSamples(0);

    QSurfaceFormat::setDefaultFormat(fmt);

    GViS::Core::LogManager::setup(); // инициализируем запись логов
    GViS::Core::AppCore core;

    QTranslator       translator; // создание экземпляра переводчика на разные языки
    const QStringList uiLanguages =
        QLocale::system().uiLanguages(); // вытаскиваем доступные в системе языки
    qCInfo(LogSystem) << "Initialize Translations...";
    bool isTanslatesLoaded = false;

    for (const QString& locale : uiLanguages) {
        QLocale loc(locale);
        if (translator.load(loc, "GVis", "_", ":/i18n")) {
            app.installTranslator(&translator);
            qCInfo(LogSystem) << "Lainguage loaded:" << loc.name();
            isTanslatesLoaded = true;
            break;
        }
    }
    if (!isTanslatesLoaded)
        qCWarning(LogSystem, "No suitable translation found. Falling back to defult (English)");

    qCInfo(LogSystem) << "Application (GViS) Starting...";
    qCDebug(LogSystem) << "Built with Qt version:" << QT_VERSION_STR;
    qCDebug(LogSystem) << "Running with Qt version:" << qVersion();

    GViS::UI::MainWindow window(&core); // создание экземпляра окна
    window.show();                      // отображение окна
    return app.exec();
}
