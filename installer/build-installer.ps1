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
$launcherSource = Join-Path $PSScriptRoot "launcher\main.cpp"
$launcherDirectory = Join-Path $PSScriptRoot ".launcher-build"
$repositoryDirectory = Join-Path $PSScriptRoot ".repository-build"
$repositoryBundle = Join-Path $PSScriptRoot ".repository.bundle"
$coreInstaller = Join-Path $PSScriptRoot ".GViS-Setup-core.exe"
$cmakeCommand = (Get-Command cmake -ErrorAction SilentlyContinue).Source
$lreleaseCommand = (Get-Command lrelease -ErrorAction SilentlyContinue).Source
$repositoryGenerator = $null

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

& $BinaryCreator -c $configFile -p $packagesDir $coreInstaller
if ($LASTEXITCODE -ne 0) {
    throw "Qt IFW binary creation failed with exit code $LASTEXITCODE"
}

$ifwBinDirectory = Split-Path -Parent $BinaryCreator
$repositoryGenerator = Join-Path $ifwBinDirectory "repogen.exe"
$launcherCompiler = Join-Path $PSScriptRoot "..\Qt\Tools\llvm-mingw1706_64\bin\clang++.exe"
if (-not (Test-Path -LiteralPath $launcherCompiler)) {
    $launcherCompiler = "C:\Qt\Tools\llvm-mingw1706_64\bin\clang++.exe"
}
if (-not (Test-Path -LiteralPath $launcherCompiler)) {
    $launcherCompiler = "C:\Qt\Tools\mingw1310_64\bin\g++.exe"
}

if (-not (Test-Path -LiteralPath $launcherSource)) {
    throw "Launcher source was not found: $launcherSource"
}
if (-not (Test-Path -LiteralPath $repositoryGenerator)) {
    throw "Qt IFW repogen.exe is required."
}
if (-not (Test-Path -LiteralPath $launcherCompiler)) {
    throw "MinGW g++.exe was not found: $launcherCompiler"
}

foreach ($temporaryPath in @($launcherDirectory, $repositoryDirectory, $repositoryBundle,
        $OutputFile)) {
    if (Test-Path -LiteralPath $temporaryPath) {
        Remove-Item -LiteralPath $temporaryPath -Recurse -Force
    }
}

New-Item -ItemType Directory -Force -Path $repositoryDirectory | Out-Null
& $repositoryGenerator -p $packagesDir $repositoryDirectory
if ($LASTEXITCODE -ne 0) {
    throw "Qt IFW repository generation failed with exit code $LASTEXITCODE"
}

$repositoryFiles = Get-ChildItem -LiteralPath $repositoryDirectory -Recurse -File
$bundleStream = [System.IO.File]::Open($repositoryBundle, [System.IO.FileMode]::Create)
$bundleWriter = New-Object System.IO.BinaryWriter($bundleStream)
try {
    $bundleWriter.Write([System.Text.Encoding]::ASCII.GetBytes("GVISREP1"))
    $bundleWriter.Write([uint32]$repositoryFiles.Count)
    foreach ($repositoryFile in $repositoryFiles) {
        $relativePath = [System.IO.Path]::GetRelativePath($repositoryDirectory, $repositoryFile.FullName).Replace("\", "/")
        $relativeBytes = [System.Text.Encoding]::UTF8.GetBytes($relativePath)
        $bundleWriter.Write([uint32]$relativeBytes.Length)
        $bundleWriter.Write([uint64]$repositoryFile.Length)
        $bundleWriter.Write($relativeBytes)
        $bundleWriter.Flush()
        $fileStream = [System.IO.File]::OpenRead($repositoryFile.FullName)
        try {
            $fileStream.CopyTo($bundleStream)
        } finally {
            $fileStream.Dispose()
        }
    }
} finally {
    $bundleWriter.Dispose()
}

New-Item -ItemType Directory -Force -Path $launcherDirectory | Out-Null
$launcherBinary = Join-Path $launcherDirectory "GViS-Setup-launcher.exe"
& $launcherCompiler -std=c++17 -O2 -municode -mwindows -static -static-libgcc -static-libstdc++ `
    $launcherSource -o $launcherBinary -lshell32 -luser32 -ladvapi32
if ($LASTEXITCODE -ne 0) {
    throw "GViS launcher compilation failed with exit code $LASTEXITCODE"
}

$installerBytes = [System.IO.File]::ReadAllBytes($coreInstaller)
$repositoryBytes = [System.IO.File]::ReadAllBytes($repositoryBundle)
$launcherBytes = [System.IO.File]::ReadAllBytes($launcherBinary)
$installerOffset = [uint64]$launcherBytes.Length
$repositoryOffset = $installerOffset + [uint64]$installerBytes.Length
$footer = New-Object byte[] 40
[System.Text.Encoding]::ASCII.GetBytes("GVISUPD1").CopyTo($footer, 0)
[System.BitConverter]::GetBytes($installerOffset).CopyTo($footer, 8)
[System.BitConverter]::GetBytes([uint64]$installerBytes.Length).CopyTo($footer, 16)
[System.BitConverter]::GetBytes($repositoryOffset).CopyTo($footer, 24)
[System.BitConverter]::GetBytes([uint64]$repositoryBytes.Length).CopyTo($footer, 32)

$outputStream = [System.IO.File]::Open($OutputFile, [System.IO.FileMode]::Create)
try {
    $outputStream.Write($launcherBytes, 0, $launcherBytes.Length)
    $outputStream.Write($installerBytes, 0, $installerBytes.Length)
    $outputStream.Write($repositoryBytes, 0, $repositoryBytes.Length)
    $outputStream.Write($footer, 0, $footer.Length)
} finally {
    $outputStream.Dispose()
}

Remove-Item -LiteralPath $launcherDirectory, $repositoryDirectory, $repositoryBundle, $coreInstaller -Recurse -Force

Write-Host "Installer created: $OutputFile"
