#include <QCommandLineParser>
#include <QCoreApplication>
#include <QImage>
#include <QtCore>

#include "raytracer/raytracer.h"
#include "raytracer/raytracescene.h"
#include "utils/ini_utils.h"
#include "utils/sceneparser.h"
#include "wfc/cityexport.h"
#include "wfc/presets.h"
#include "wfc/solver.h"
#include <iostream>

// Usage: projects_ray --wfc <width> <depth> <seed> <output.json> [preset]
// Presets are listed in wfc/presets.h (default if omitted).
static int runWfc(const QStringList &args) {
    if (args.size() != 6 && args.size() != 7) {
        std::cerr
            << "Usage: --wfc <width> <depth> <seed> <output.json> [preset]"
            << std::endl;
        return 1;
    }
    int w = args[2].toInt(), d = args[3].toInt();
    uint32_t seed = args[4].toUInt();
    std::string out = args[5].toStdString();
    std::string preset = args.size() == 7 ? args[6].toStdString() : "default";

    if (!wfc::isPreset(preset)) {
        std::cerr << "Unknown preset \"" << preset << "\". Options:";
        for (const auto &n : wfc::presetNames())
            std::cerr << " " << n;
        std::cerr << std::endl;
        return 1;
    }

    wfc::Tileset tiles = wfc::makePresetTileset(preset);
    wfc::Solver solver(tiles, w, d, seed);
    wfc::applyPresetConstraints(preset, tiles, solver);
    bool ok = solver.run();

    std::cout << "preset: " << preset << "\n"
              << solver.toAscii() << "solved: " << ok
              << "  valid: " << solver.validate()
              << "  restarts: " << solver.restarts()
              << "  final seed: " << solver.finalSeed() << std::endl;

    if (!ok) {
        std::cout << "No solution found; scenefile not written." << std::endl;
        return 0; // a reported failure is an expected outcome for some tests
    }

    wfc::CityParams params;
    params.seed = seed;
    if (!wfc::exportScenefile(solver, tiles, params, out)) {
        std::cerr << "Error: failed to write \"" << out << "\"" << std::endl;
        return 1;
    }
    std::cout << "Wrote scenefile to \"" << out << "\"" << std::endl;
    return 0;
}

int main(int argc, char *argv[]) {
    QCoreApplication a(argc, argv);

    // WFC city generation mode (checked before QCommandLineParser, which
    // rejects unknown options)
    if (a.arguments().size() > 1 && a.arguments()[1] == "--wfc") {
        return runWfc(a.arguments());
    }

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addPositionalArgument("config", "Path of the config file.");
    parser.process(a);

    auto positionalArgs = parser.positionalArguments();
    if (positionalArgs.size() != 1) {
        std::cerr << "Not enough arguments. Please provide a path to a config "
                     "file (.ini) as a command-line argument."
                  << std::endl;
        a.exit(1);
        return 1;
    }

    QSettings settings(positionalArgs[0], QSettings::IniFormat);
    QString iScenePath = settings.value("IO/scene").toString();
    QString oImagePath = settings.value("IO/output").toString();

    RenderData metaData;
    bool success = SceneParser::parse(iScenePath.toStdString(), metaData);

    if (!success) {
        std::cerr << "Error loading scene: \"" << iScenePath.toStdString()
                  << "\"" << std::endl;
        a.exit(1);
        return 1;
    }

    // Raytracing-relevant code starts here

    int width = settings.value("Canvas/width").toInt();
    int height = settings.value("Canvas/height").toInt();

    // Extracting data pointer from Qt's image API
    QImage image = QImage(width, height, QImage::Format_RGBX8888);
    image.fill(Qt::black);
    RGBA *data = reinterpret_cast<RGBA *>(image.bits());

    // Setting up the raytracer
    RayTracer::Config rtConfig{};
    rtConfig.enableShadow = settings.value("Feature/shadows").toBool();
    rtConfig.enableReflection = settings.value("Feature/reflect").toBool();
    rtConfig.enableRefraction = settings.value("Feature/refract").toBool();

    rtConfig.enableTextureMap = settings.value("Feature/texture").toBool();

    if (rtConfig.enableTextureMap)
        rtConfig.textureFilterType = IniUtils::textureFilterTypeFromString(
            settings.value("Feature/texture-filter").toString());

    rtConfig.enableParallelism = settings.value("Feature/parallel").toBool();

    rtConfig.enableSuperSample =
        settings.value("Feature/super-sample").toBool();
    if (settings.contains("Settings/samples-per-pixel"))
        rtConfig.samplesPerPixel =
            settings.value("Settings/samples-per-pixel").toInt();
    if (settings.contains("Settings/super-sampler-pattern"))
        rtConfig.superSamplerPattern = IniUtils::superSamplerPatternFromString(
            settings.value("Settings/super-sampler-pattern").toString());

    // if (settings.contains("Settings/skybox-texture"))
    //    rtConfig.skybox = IniUtils::superSamplerPatternFromString(
    //      settings.value("Settings/skybox-texture").toString());

    rtConfig.exposure = settings.value("Settings/exposure", 1.0f).toFloat();

    rtConfig.intensity = settings.value("Settings/intensity", 1.0f).toFloat();
    rtConfig.enableAcceleration =
        settings.value("Feature/acceleration").toBool();
    rtConfig.enableDepthOfField =
        settings.value("Feature/depthoffield").toBool();
    rtConfig.maxRecursiveDepth =
        settings.value("Settings/maximum-recursive-depth").toInt();
    rtConfig.exposure = settings.value("Settings/exposure", 1.0f).toFloat();
    rtConfig.intensity = settings.value("Settings/intensity", 1.0f).toFloat();
    rtConfig.enableHDR = settings.value("Feature/hdr", false).toBool();
    rtConfig.enableMotionBlur =
        settings.value("Feature/motionblur", false).toBool();
    rtConfig.enableSkybox = settings.value("Feature/skybox", false).toBool();
    rtConfig.enableGammaCorrection =
        settings.value("Feature/gamma", false).toBool();
    rtConfig.onlyRenderNormals =
        settings.value("Settings/only-render-normals").toBool();

    rtConfig.enableMipMapping = settings.value("Feature/mipmapping").toBool();
    rtConfig.enableParallax = settings.value("Feature/parallax").toBool();
    if (rtConfig.textureFilterType == TextureFilterType::Trilinear &&
        !rtConfig.enableMipMapping) {
        std::cerr << "Error: Trilinear filtering requires mip-mapping."
                  << std::endl;
        a.exit(1);
        return 1;
    }

    RayTracer raytracer{rtConfig};

    RayTraceScene rtScene{width, height, metaData};

    // Note that we're passing `data` as a pointer (to its first element)
    // Recall from Lab 1 that you can access its elements like this: `data[i]`
    raytracer.render(data, rtScene);

    // Saving the image
    success = image.save(oImagePath);
    if (!success) {
        success = image.save(oImagePath, "PNG");
    }
    if (success) {
        std::cout << "Saved rendered image to \"" << oImagePath.toStdString()
                  << "\"" << std::endl;
    } else {
        std::cerr << "Error: failed to save image to \""
                  << oImagePath.toStdString() << "\"" << std::endl;
    }

    a.exit();
    return 0;
}
