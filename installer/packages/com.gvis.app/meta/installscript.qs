function Component() {
    installer.addWizardPage(component, "WelcomePage", QInstaller.Introduction);
    var page = component.userInterface("WelcomePage");
    page.complete = true;

    page.themeCombo.currentIndexChanged.connect(function(index) {
        if (index === 1) {
            page.window().setStyleSheet(darkStyleSheet());
        } else {
            page.window().setStyleSheet(lightStyleSheet());
        }
    });
}

function lightStyleSheet() {
    return "QWidget { color: #1f2937; background-color: #f6f8fb; font-family: 'Segoe UI'; font-size: 10pt; }"
        + " QWizard { background-color: #f6f8fb; }"
        + " QLabel#titleLabel { color: #111827; font-size: 24px; font-weight: 600; }"
        + " QLabel#subtitleLabel, QLabel#themeLabel { color: #536174; }"
        + " QPushButton { color: #ffffff; background-color: #2563eb; border: 1px solid #1d4ed8; border-radius: 8px; min-height: 34px; padding: 0 18px; }"
        + " QPushButton:hover { background-color: #3b82f6; } QPushButton:pressed { background-color: #1d4ed8; }"
        + " QLineEdit, QComboBox { color: #1f2937; background-color: #ffffff; border: 1px solid #cbd5e1; border-radius: 6px; min-height: 30px; padding: 0 8px; }";
}

function darkStyleSheet() {
    return "QWidget { color: #e5e7eb; background-color: #111827; font-family: 'Segoe UI'; font-size: 10pt; }"
        + " QWizard { background-color: #111827; }"
        + " QLabel#titleLabel { color: #f9fafb; font-size: 24px; font-weight: 600; }"
        + " QLabel#subtitleLabel, QLabel#themeLabel { color: #aeb9c8; }"
        + " QPushButton { color: #ffffff; background-color: #3b82f6; border: 1px solid #60a5fa; border-radius: 8px; min-height: 34px; padding: 0 18px; }"
        + " QPushButton:hover { background-color: #60a5fa; } QPushButton:pressed { background-color: #2563eb; }"
        + " QLineEdit, QComboBox { color: #f3f4f6; background-color: #1f2937; border: 1px solid #4b5563; border-radius: 6px; min-height: 30px; padding: 0 8px; }"
        + " QProgressBar { color: #e5e7eb; background-color: #374151; border: none; border-radius: 5px; min-height: 10px; }"
        + " QProgressBar::chunk { background-color: #3b82f6; border-radius: 5px; }";
}

Component.prototype.createOperations = function() {
    component.createOperations();

    if (systemInfo.productType === "windows") {
        component.addOperation(
            "CreateShortcut",
            "@TargetDir@/bin/GViS.exe",
            "@DesktopDir@/GViS.lnk",
            "workingDirectory=@TargetDir@",
            "description=GViS Visualization Tool"
        );
    }
};
