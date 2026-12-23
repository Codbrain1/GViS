function Component() {
}

Component.prototype.createOperations = function() {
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