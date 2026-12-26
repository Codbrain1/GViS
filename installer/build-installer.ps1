param(
    [string]$BuildDir = (Join-Path $PSScriptRoot "..\build"),
    [string]$Configuration = "Release",
    [string]$OutputFile = (Join-Path $PSScriptRoot "GViS-Setup.exe"),
    [string]$BinaryCreator = $env:IFW_BINARYCREATOR,
    [switch]$Build
)

$ErrorActionPreference = "Stop"

$packageData = Join-Path $PSScriptRoot "packages\com.gvis.app\data"
$configDir = Join-Path $PSScriptRoot "config"
$configFile = Join-Path $configDir "config.xml"
$packagesDir = Join-Path $PSScriptRoot "packages"
$cmakeCommand = (Get-Command cmake -ErrorAction SilentlyContinue).Source
$lreleaseCommand = (Get-Command lrelease -ErrorAction SilentlyContinue).Source

if ([string]::IsNullOrWhiteSpace($cmakeCommand)) {
    $cacheFile = Join-Path $BuildDir "CMakeCache.txt"
    if (Test-Path -LiteralPath $cacheFile) {
        $cacheLine = Select-String -LiteralPath $cacheFile -Pattern '^CMAKE_COMMAND:INTERNAL=(.+)$' | Select-Object -First 1
        if ($cacheLine) {
            $cmakeCommand = $cacheLine.Matches[0].Groups[1].Value
        }
    }
}

if ([string]::IsNullOrWhiteSpace($cmakeCommand) -or -not (Test-Path -LiteralPath $cmakeCommand)) {
    throw "CMake was not found. Add cmake.exe to PATH or configure CMAKE_COMMAND in CMakeCache.txt."
}

if (-not (Test-Path -LiteralPath $BuildDir)) {
    throw "Build directory not found: $BuildDir"
}

if ([string]::IsNullOrWhiteSpace($lreleaseCommand)) {
    $lreleaseCandidates = @(
        "C:\Qt\6.11.1\mingw_64\bin\lrelease.exe",
        "C:\Qt\6.12.0\mingw_64\bin\lrelease.exe",
        "C:\Qt\6.10.3\mingw_64\bin\lrelease.exe"
    ) | Where-Object { Test-Path -LiteralPath $_ }
    $lreleaseCommand = $lreleaseCandidates | Select-Object -First 1
}

if ([string]::IsNullOrWhiteSpace($lreleaseCommand) -or -not (Test-Path -LiteralPath $lreleaseCommand)) {
    throw "lrelease.exe was not found. Add Qt's bin directory to PATH."
}

foreach ($language in @("en", "ru")) {
    $translationSource = Join-Path $PSScriptRoot "packages\com.gvis.app\meta\$language.ts"
    $translationTarget = Join-Path $PSScriptRoot "packages\com.gvis.app\meta\$language.qm"
    & $lreleaseCommand $translationSource -qm $translationTarget
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to compile installer translation: $translationSource"
    }
}

if ($Build) {
    & $cmakeCommand --build $BuildDir --config $Configuration --target GViS
    if ($LASTEXITCODE -ne 0) {
        throw "Release build failed with exit code $LASTEXITCODE"
    }
}

if (Test-Path -LiteralPath $packageData) {
    Get-ChildItem -LiteralPath $packageData -Force | Remove-Item -Recurse -Force
} else {
    New-Item -ItemType Directory -Force -Path $packageData | Out-Null
}

& $cmakeCommand --install $BuildDir --config $Configuration --prefix $packageData
if ($LASTEXITCODE -ne 0) {
    throw "Installing the Release files into the IFW package failed with exit code $LASTEXITCODE"
}

if ([string]::IsNullOrWhiteSpace($BinaryCreator) -or -not (Test-Path -LiteralPath $BinaryCreator)) {
    $ifwRoots = @(
        (Join-Path $PSScriptRoot "..\Qt\Tools\QtInstallerFramework"),
        "C:\Qt\Tools\QtInstallerFramework"
    ) | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -Unique

    $discoveredBinaryCreators = foreach ($ifwRoot in $ifwRoots) {
        Get-ChildItem -LiteralPath $ifwRoot -Filter "binarycreator.exe" -File -Recurse -ErrorAction SilentlyContinue
    }

    $BinaryCreator = $discoveredBinaryCreators |
        Sort-Object FullName -Descending |
        Select-Object -First 1 -ExpandProperty FullName
}

if ([string]::IsNullOrWhiteSpace($BinaryCreator) -or -not (Test-Path -LiteralPath $BinaryCreator)) {
    throw "binarycreator.exe not found. Set IFW_BINARYCREATOR to its full path."
}

& $BinaryCreator -c $configFile -p $packagesDir $OutputFile
if ($LASTEXITCODE -ne 0) {
    throw "Qt IFW binary creation failed with exit code $LASTEXITCODE"
}

Write-Host "Installer created: $OutputFile"
