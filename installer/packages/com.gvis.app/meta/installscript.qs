function Component() {
}

Component.prototype.createOperations = function() {
    if (systemInfo.productType === "windows") {
        component.addOperation(
            "Execute",
            "cmd.exe",
            "/C",
            "taskkill /F /IM GViS.exe >nul 2>&1 || exit /B 0"
        );
    }

    component.createOperations();

    if (systemInfo.productType === "windows") {
        component.addOperation(
            "CreateShortcut",
            "@TargetDir@/bin/GViS.exe",
            "@DesktopDir@/GViS.lnk",
            "workingDirectory=@TargetDir@/bin",
            "description=GViS Visualization Tool"
        );
        component.addOperation(
            "CreateShortcut",
            "@TargetDir@/bin/GViS.exe",
            "@StartMenuDir@/GViS.lnk",
            "workingDirectory=@TargetDir@/bin",
            "description=GViS Visualization Tool"
        );
    }
};