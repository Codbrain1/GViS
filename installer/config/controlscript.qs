var currentTheme = 2; // 0 = Светлая, 1 = Тёмная, 2 = Системная
var attachedPage = null;
var themeWidgetConnected = false;

var ALL_PAGES = [
    QInstaller.Introduction,
    QInstaller.TargetDirectory,
    QInstaller.ComponentSelection,
    QInstaller.LicenseCheck,
    QInstaller.StartMenuSelection,
    QInstaller.ReadyForInstallation,
    QInstaller.PerformInstallation,
    QInstaller.InstallationFinished
];

function Controller() {
    installer.setDefaultPageVisible(QInstaller.Introduction, true);
    installer.setDefaultPageVisible(QInstaller.TargetDirectory, true);
    installer.setDefaultPageVisible(QInstaller.ComponentSelection, true);
    installer.setDefaultPageVisible(QInstaller.ReadyForInstallation, true);
    installer.setDefaultPageVisible(QInstaller.PerformInstallation, true);
    installer.setDefaultPageVisible(QInstaller.InstallationFinished, true);
}


function getApplicationComponent() {
    var components = installer.components("^com\\.gvis\\.app$");
    return components && components.length > 0 ? components[0] : null;
}
