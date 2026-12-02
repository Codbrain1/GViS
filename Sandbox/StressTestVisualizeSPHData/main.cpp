#include "Common/Structures/ObjectRegistryStructures.h"
#include "Visualize/Layers/Implementations/SPH/SPHPointsLayerSettings.h"
#include "Visualize/Layers/LayerFactory.h"
#include "Visualize/Views/View3D/AbstractView3D.h"
#include "Visualize/Views/View3D/OpenGL3DWidget/GLViewport.h"
#include "Visualize/Views/ViewFactory.h"
#include "IO/ReaderFactory.h"
#include "IO/SchemePresets.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QElapsedTimer>
#include <QLoggingCategory>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOffscreenSurface>
#include <QSurfaceFormat>
#include <QProcess>
#include <QRegularExpression>
#include <QTextStream>
#include <vtkPolyData.h>
#include <vtkSmartPointer.h>

#include <algorithm>
#include <memory>

namespace {

struct TemperatureSample {
    double cpuC = -1.0;
    double gpuC = -1.0;
};

struct FrameStatistics {
    double averageMs = 0.0;
    double minimumMs = 0.0;
    double maximumMs = 0.0;
};

bool supportsRequiredOpenGL(QString* error) {
    QSurfaceFormat requestedFormat;
    requestedFormat.setVersion(3, 3);
    requestedFormat.setProfile(QSurfaceFormat::CoreProfile);

    QOffscreenSurface surface;
    surface.setFormat(requestedFormat);
    surface.create();
    if (!surface.isValid()) {
        *error = "Unable to create an offscreen surface for the OpenGL capability check.";
        return false;
    }

    QOpenGLContext context;
    context.setFormat(requestedFormat);
    if (!context.create() || !context.makeCurrent(&surface)) {
        *error = "Unable to create an OpenGL 3.3 Core context.";
        return false;
    }

    const QSurfaceFormat actualFormat = context.format();
    context.doneCurrent();
    if (actualFormat.majorVersion() < 3 ||
        (actualFormat.majorVersion() == 3 && actualFormat.minorVersion() < 3) ||
        actualFormat.profile() != QSurfaceFormat::CoreProfile) {
        *error = QString("OpenGL 3.3 Core is required, but the driver provided OpenGL %1.%2, profile %3.")
                     .arg(actualFormat.majorVersion())
                     .arg(actualFormat.minorVersion())
                     .arg(static_cast<int>(actualFormat.profile()));
        return false;
    }

    return true;
}

TemperatureSample readTemperatures() {
    TemperatureSample sample;

#ifdef Q_OS_WIN
    QProcess nvidiaSmi;
    nvidiaSmi.start("nvidia-smi",
                    {"--query-gpu=temperature.gpu",
                     "--format=csv,noheader,nounits"});
    if (nvidiaSmi.waitForStarted(2000) &&
        nvidiaSmi.waitForFinished(3000)) {
        if (nvidiaSmi.exitStatus() == QProcess::NormalExit &&
            nvidiaSmi.exitCode() == 0) {
            const QStringList lines =
                QString::fromLocal8Bit(nvidiaSmi.readAllStandardOutput()).split('\n');
            for (const QString& line : lines) {
                bool ok = false;
                const double temperature = line.trimmed().toDouble(&ok);
                if (ok)
                    sample.gpuC = sample.gpuC < 0.0
                                      ? temperature
                                      : std::max(sample.gpuC, temperature);
            }
        }
    } else {
        nvidiaSmi.kill();
    }

    QProcess powershell;
    powershell.start(
        "powershell.exe",
        {"-NoProfile",
         "-NonInteractive",
         "-Command",
         "$lhmNamespaces = 'root/LHM','root/LibreHardwareMonitor','root/OpenHardwareMonitor'; "
         "$cpuValues = @(); $gpuValues = @(); "
         "foreach ($ns in $lhmNamespaces) { "
         "  $sensors = Get-CimInstance -Namespace $ns -ClassName Sensor -ErrorAction SilentlyContinue | "
         "    Where-Object { $_.SensorType -eq 'Temperature' }; "
         "  foreach ($s in $sensors) { "
         "    if (($s.Name -match 'CPU|Core|Package') -or ($s.Parent -match 'cpu')) { $cpuValues += [double]$s.Value } "
         "    if (($s.Name -match 'GPU') -or ($s.Parent -match 'gpu')) { $gpuValues += [double]$s.Value } "
         "  } "
         "} "
         "if ($cpuValues.Count -gt 0) { "
         "  $cpuMax = ($cpuValues | Measure-Object -Maximum).Maximum; "
         "  Write-Output ('LHMCPU=' + $cpuMax.ToString([CultureInfo]::InvariantCulture)); "
         "} "
         "if ($gpuValues.Count -gt 0) { "
         "  $gpuMax = ($gpuValues | Measure-Object -Maximum).Maximum; "
         "  Write-Output ('LHMGPU=' + $gpuMax.ToString([CultureInfo]::InvariantCulture)); "
         "} "
         "$thermalValues = Get-CimInstance -Namespace root/wmi -ClassName "
         "MSAcpi_ThermalZoneInformation -ErrorAction SilentlyContinue "
         "| ForEach-Object { $_.CurrentTemperature }; "
         "if ($thermalValues) { "
         "  $thermalMax = ($thermalValues | Measure-Object -Maximum).Maximum; "
         "  Write-Output ('ACPITEMP=' + ($thermalMax / 10 - 273.15).ToString([CultureInfo]::InvariantCulture)); "
         "}"});
    if (powershell.waitForStarted(2000) &&
        powershell.waitForFinished(5000)) {
        if (powershell.exitStatus() == QProcess::NormalExit &&
            powershell.exitCode() == 0) {
            const QStringList lines =
                QString::fromLocal8Bit(powershell.readAllStandardOutput()).split('\n');
            for (const QString& line : lines) {
                bool ok = false;
                const QString trimmed = line.trimmed();
                if (trimmed.startsWith("LHMCPU=", Qt::CaseInsensitive) ||
                    trimmed.startsWith("ACPITEMP=", Qt::CaseInsensitive)) {
                    const double temperatureC =
                        trimmed.section('=', 1, 1).trimmed().toDouble(&ok);
                    if (ok) {
                        sample.cpuC = sample.cpuC < 0.0
                                          ? temperatureC
                                          : std::max(sample.cpuC, temperatureC);
                    }
                } else if (trimmed.startsWith("LHMGPU=", Qt::CaseInsensitive)) {
                    const double temperatureC =
                        trimmed.section('=', 1, 1).trimmed().toDouble(&ok);
                    if (ok) {
                        sample.gpuC = sample.gpuC < 0.0
                                          ? temperatureC
                                          : std::max(sample.gpuC, temperatureC);
                    }
                }
            }
        }
    } else {
        powershell.kill();
    }
#endif

    return sample;
}

bool renderAndWait(GViS::Visualize::Views::View3D::GLViewport& viewport) {
    viewport.repaint();

    viewport.makeCurrent();
    QOpenGLContext* context = viewport.context();
    if (!context) {
        viewport.doneCurrent();
        return false;
    }
    context->functions()->glFinish();
    viewport.doneCurrent();
    return true;
}

FrameStatistics measureResidentFrames(GViS::Visualize::Views::View3D::GLViewport& viewport,
                                      int                                         frameCount) {
    QVector<double> frameTimes;
    frameTimes.reserve(frameCount);

    for (int frame = 0; frame < frameCount; ++frame) {
        QElapsedTimer timer;
        timer.start();
        if (!renderAndWait(viewport))
            return {};
        frameTimes.append(timer.nsecsElapsed() / 1'000'000.0);
    }

    const auto [minimum, maximum] = std::minmax_element(frameTimes.cbegin(), frameTimes.cend());
    double totalMs                = 0.0;
    for (const double frameTime : frameTimes)
        totalMs += frameTime;

    return {totalMs / frameTimes.size(), *minimum, *maximum};
}

} // namespace

int main(int argc, char* argv[]) {
    QApplication::setAttribute(Qt::AA_ShareOpenGLContexts, true);
    QApplication::setAttribute(Qt::AA_UseDesktopOpenGL, true);
    QApplication app(argc, argv);
    QLoggingCategory::setFilterRules("*.debug=false");

    QCommandLineParser parser;
    parser.setApplicationDescription("Measure first-frame GPU upload and resident SPH rendering.");
    parser.addHelpOption();
    parser.addPositionalArgument("directory", "Directory containing GViS BIN V2 files.");
    QCommandLineOption warmupOption({"w", "warmup"},
                                    "Number of unmeasured resident frames.",
                                    "count",
                                    "5");
    QCommandLineOption framesOption({"f", "frames"},
                                    "Number of measured resident frames.",
                                    "count",
                                    "60");
    QCommandLineOption widthOption("width", "Render width in pixels.", "pixels", "1920");
    QCommandLineOption heightOption("height", "Render height in pixels.", "pixels", "1080");
    QCommandLineOption minParticlesOption({"min-particles", "particles-from", "from-particles"},
                                          "Benchmark only files with at least this many particles.",
                                          "count");
    QCommandLineOption maxParticlesOption({"max-particles", "particles-to", "to-particles"},
                                          "Benchmark only files with at most this many particles.",
                                          "count");
    QCommandLineOption noTemperaturesOption("no-temperatures",
                                            "Do not query CPU and GPU temperatures.");
    parser.addOption(warmupOption);
    parser.addOption(framesOption);
    parser.addOption(widthOption);
    parser.addOption(heightOption);
    parser.addOption(minParticlesOption);
    parser.addOption(maxParticlesOption);
    parser.addOption(noTemperaturesOption);
    parser.process(app);

    const QStringList positionalArguments = parser.positionalArguments();
    if (positionalArguments.size() != 1) {
        parser.showHelp(1);
    }

    bool      ok           = false;
    const int warmupFrames = parser.value(warmupOption).toInt(&ok);
    if (!ok || warmupFrames < 0) {
        qCritical("--warmup must be a non-negative integer");
        return 1;
    }
    const int measuredFrames = parser.value(framesOption).toInt(&ok);
    if (!ok || measuredFrames < 1) {
        qCritical("--frames must be a positive integer");
        return 1;
    }
    const int renderWidth = parser.value(widthOption).toInt(&ok);
    if (!ok || renderWidth < 1) {
        qCritical("--width must be a positive integer");
        return 1;
    }
    const int renderHeight = parser.value(heightOption).toInt(&ok);
    if (!ok || renderHeight < 1) {
        qCritical("--height must be a positive integer");
        return 1;
    }
    qlonglong minParticles = 1;
    if (parser.isSet(minParticlesOption)) {
        minParticles = parser.value(minParticlesOption).toLongLong(&ok);
        if (!ok || minParticles < 1) {
            qCritical("--min-particles must be a positive integer");
            return 1;
        }
    }
    qlonglong maxParticles = -1;
    if (parser.isSet(maxParticlesOption)) {
        maxParticles = parser.value(maxParticlesOption).toLongLong(&ok);
        if (!ok || maxParticles < 1) {
            qCritical("--max-particles must be a positive integer");
            return 1;
        }
    }
    if (maxParticles >= 0 && maxParticles < minParticles) {
        qCritical("--max-particles must be greater than or equal to --min-particles");
        return 1;
    }

    QDir                inputDirectory(positionalArguments.front());
    const QFileInfoList files =
        inputDirectory.entryInfoList({"*.bin", "*.BIN"}, QDir::Files | QDir::Readable, QDir::Name);
    if (files.isEmpty()) {
        qCritical().noquote() << "No BIN files found in" << inputDirectory.absolutePath();
        return 1;
    }

    QString openGLError;
    if (!supportsRequiredOpenGL(&openGLError)) {
        qCritical().noquote() << "OpenGL initialization failed:" << openGLError
                              << "Install a current GPU driver that supports OpenGL 3.3 Core.";
        return 1;
    }

    auto view =
        GViS::Visualize::Views::ViewFactory::createView(GViS::Visualize::Views::ViewType::OpenGL3D);
    auto  view3d = std::dynamic_pointer_cast<GViS::Visualize::Views::AbstractView3D>(view);
    auto* viewport =
        view3d ? qobject_cast<GViS::Visualize::Views::View3D::GLViewport*>(view3d->getWidget())
               : nullptr;
    if (!viewport) {
        qCritical("Unable to create OpenGL 3D viewport");
        return 1;
    }

    viewport->setAttribute(Qt::WA_DontShowOnScreen, true);
    viewport->resize(renderWidth, renderHeight);
    view3d->setGridVisible(false);
    view3d->setAxisVisible(false);
    viewport->show();
    QCoreApplication::processEvents();

    if (!viewport->isValid()) {
        qCritical("Failed to create an OpenGL context. A hardware OpenGL 3.3 context is required.");
        return 1;
    }

    auto reader = GViS::IO::createReader(GViS::IO::FileFormat::BIN);
    if (!reader) {
        qCritical("Failed to create BIN reader");
        return 1;
    }
    reader->setPolicy(GViS::IO::FilePolicy::ForceStandart);

    QTextStream output(stdout);
    output << "Benchmarking " << files.size() << " file(s)";
    if (parser.isSet(minParticlesOption) || parser.isSet(maxParticlesOption)) {
        output << " with particle count";
        if (parser.isSet(minParticlesOption))
            output << " >= " << minParticles;
        if (parser.isSet(maxParticlesOption))
            output << " <= " << maxParticles;
    }
    output << " at " << renderWidth << 'x' << renderHeight << ", " << measuredFrames
           << " resident frame(s), " << warmupFrames << " warm-up frame(s).\n";
    output << "First frame includes GL initialization, CPU-to-GPU upload, and rendering.\n";
    output << "Resident frames exclude file reading and GPU upload. Timings wait for GPU "
              "completion.\n\n";

    const auto presets  = GViS::IO::ReadSchemePresets::getStandardPresets();
    const auto schemeIt = std::find_if(presets.cbegin(), presets.cend(), [](const auto& preset) {
        return preset.first.type == GViS::Visualize::EntityType::DarkMatter &&
               preset.first.format == GViS::IO::FileFormat::BIN &&
               preset.first.mpv == GViS::IO::ModelingProgrammVersion::V2;
    });
    if (schemeIt == presets.cend()) {
        qCritical("DarkMatter BIN V2 scheme is not registered");
        return 1;
    }

    const bool queryTemperatures = !parser.isSet(noTemperaturesOption);
    if (queryTemperatures) {
        output << "CPU and GPU temperatures are sampled at the start and end of each "
                  "benchmark.\n";
        output << "Unavailable temperatures are shown as n/a.\n\n";
    }

    for (const QFileInfo& file : files) {
        const TemperatureSample startTemperatures =
            queryTemperatures ? readTemperatures() : TemperatureSample{};

        QElapsedTimer readTimer;
        readTimer.start();
        auto         readResult = reader->read(file.absoluteFilePath(), schemeIt->second);
        const double readMs     = readTimer.nsecsElapsed() / 1'000'000.0;
        if (!readResult.isSuccess()) {
            output << file.fileName() << ": read failed\n";
            continue;
        }

        auto* polyData = vtkPolyData::SafeDownCast(readResult.data);
        if (!polyData || !polyData->GetPoints() ||
            polyData->GetPoints()->GetNumberOfPoints() == 0) {
            output << file.fileName() << ": no particle positions\n";
            continue;
        }
        const qlonglong particleCount = polyData->GetPoints()->GetNumberOfPoints();
        if (particleCount < minParticles ||
            (maxParticles >= 0 && particleCount > maxParticles)) {
            continue;
        }

        const auto dataNode =
            std::make_shared<GViS::Core::DataNode>(vtkSmartPointer<vtkDataSet>(polyData),
                                                   file.fileName(),
                                                   0.0,
                                                   GViS::Visualize::EntityType::DarkMatter);
        auto renderLayer = GViS::Visualize::Layers::LayerFactory::createLayerRenderer(
            dataNode,
            GViS::Visualize::Layers::RenderLayerType::SPH);
        auto settings = std::make_shared<GViS::Visualize::Layers::SPHPointsLayerSettings>();
        settings->setColorByField("Mass");
        settings->setAutoRange(false);
        settings->setRangeMin(0.0);
        settings->setRangeMax(1.0);
        renderLayer->setData(dataNode);
        renderLayer->setSettings(settings);

        const QUuid   layerId = QUuid::createUuid();
        QElapsedTimer firstFrameTimer;
        firstFrameTimer.start();
        view3d->attachRenderLayer(layerId, renderLayer);
        const bool   firstFrameRendered = renderAndWait(*viewport);
        const double firstFrameMs       = firstFrameTimer.nsecsElapsed() / 1'000'000.0;
        if (!firstFrameRendered) {
            output << file.fileName() << ": OpenGL rendering failed\n";
            view3d->detachRenderLayer(layerId);
            continue;
        }

        bool warmupSucceeded = true;
        for (int frame = 0; frame < warmupFrames; ++frame) {
            if (!renderAndWait(*viewport)) {
                warmupSucceeded = false;
                break;
            }
        }
        if (!warmupSucceeded) {
            output << file.fileName() << ": OpenGL warm-up failed\n";
            view3d->detachRenderLayer(layerId);
            continue;
        }

        const FrameStatistics resident = measureResidentFrames(*viewport, measuredFrames);
        const TemperatureSample endTemperatures =
            queryTemperatures ? readTemperatures() : TemperatureSample{};
        view3d->detachRenderLayer(layerId);
        renderLayer.reset();
        QCoreApplication::processEvents();

        output.setRealNumberNotation(QTextStream::FixedNotation);
        output.setRealNumberPrecision(3);
        output << file.fileName() << " | particles=" << particleCount
               << " | read=" << readMs << " ms"
               << " | first-frame=" << firstFrameMs << " ms"
               << " | resident=" << resident.averageMs << " ms (" << (1'000.0 / resident.averageMs)
               << " FPS, min=" << resident.minimumMs << " ms, max=" << resident.maximumMs
               << " ms)";
        if (queryTemperatures) {
            output << " | CPU=";
            if (startTemperatures.cpuC >= 0.0)
                output << startTemperatures.cpuC << " -> ";
            else
                output << "n/a";
            if (endTemperatures.cpuC >= 0.0)
                output << endTemperatures.cpuC << " C";
            else if (startTemperatures.cpuC >= 0.0)
                output << "n/a";

            output << " | GPU=";
            if (startTemperatures.gpuC >= 0.0)
                output << startTemperatures.gpuC << " -> ";
            else
                output << "n/a";
            if (endTemperatures.gpuC >= 0.0)
                output << endTemperatures.gpuC << " C";
            else if (startTemperatures.gpuC >= 0.0)
                output << "n/a";
        }
        output << '\n';
        output.flush();
    }

    return 0;
}
