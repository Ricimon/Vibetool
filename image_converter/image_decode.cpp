#include "image_decode.h"

#include <QFile>
#include <QFileInfo>

#if defined(WEBP_SUPPORT)
#include <webp/decode.h>
#endif
#if defined(AVIF_SUPPORT)
#include <avif/avif.h>
#endif

#include <cstring>
#include <vector>

namespace {

#if defined(WEBP_SUPPORT)
// Decodes a WebP file into an RGBA image (the app's own copy; Qt cannot open WebP).
QImage decodeWebP(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QByteArray data = file.readAll();

    int width = 0, height = 0;
    uint8_t *rgba = WebPDecodeRGBA(reinterpret_cast<const uint8_t *>(data.constData()),
                                    data.size(), &width, &height);
    if (!rgba)
        return {};

    // WebP's RGBA rows come bottom-up; QImage rows are top-down.
    QImage image(width, height, QImage::Format_RGBA8888);
    const auto rowBytes = size_t(width) * 4;
    for (int y = 0; y < height; ++y)   // last file row -> first image row
        std::memcpy(image.scanLine(y), rgba + size_t(height - 1 - y) * rowBytes, rowBytes);

    WebPFree(rgba);
    return image;
}
#endif

#if defined(AVIF_SUPPORT)
// Decodes an AVIF file into an RGBA image (the app's own copy; Qt cannot open AVIF).
QImage decodeAvif(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QByteArray data = file.readAll();

    avifDecoder *decoder = avifDecoderCreate();
    avifImage image = {};   // simple interface: libavif fills this in, we free its contents
    const avifResult result = avifDecoderReadMemory(decoder, &image,
                                                    reinterpret_cast<const uint8_t *>(data.constData()),
                                                    data.size());
    if (result != AVIF_RESULT_OK) {
        avifDecoderDestroy(decoder);
        return {};
    }

    const int width = image.width;
    const int height = image.height;

    avifRGBImage rgb;
    avifRGBImageSetDefaults(&rgb, &image);   // RGBA by default
    rgb.depth = 8;
    rgb.rowBytes = uint32_t(width) * 4;
    std::vector<uint8_t> pixels(size_t(width) * size_t(height) * 4);
    rgb.pixels = pixels.data();

    const avifResult conversion = avifImageYUVToRGB(&image, &rgb);   // top-down RGBA out
    // image lives on our stack: free only what libavif allocated inside it —
    // NOT the struct itself (avifImageDestroy would free the pointer).
    avifImageFreePlanes(&image, AVIF_PLANES_ALL);
    avifRWDataFree(&image.icc);
    avifRWDataFree(&image.exif);
    avifRWDataFree(&image.xmp);
    avifDecoderDestroy(decoder);
    if (conversion != AVIF_RESULT_OK)
        return {};

    QImage imageOut(width, height, QImage::Format_RGBA8888);
    for (int y = 0; y < height; ++y)
        std::memcpy(imageOut.scanLine(y), pixels.data() + size_t(y) * size_t(width) * 4,
                    size_t(width) * 4);
    return imageOut;
}
#endif

}   // namespace

QImage decodeForeignImage(const QString &path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
#if defined(WEBP_SUPPORT)
    if (suffix == "webp")
        return decodeWebP(path);
#endif
#if defined(AVIF_SUPPORT)
    if (suffix == "avif")
        return decodeAvif(path);
#endif
    return {};
}
