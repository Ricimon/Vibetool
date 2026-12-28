#include "video_tools.h"

#include <QAudioOutput>
#include <QColor>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDir>
#include <QDropEvent>
#include <QFile>
#include <QFileInfo>
#include <QDoubleValidator>
#include <QFrame>
#include <QHBoxLayout>
#include <QPainter>
#include <QSpinBox>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QMediaMetaData>
#include <QMediaPlayer>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QThread>
#include <QTimer>
#include <QImage>
#include <QVideoFrame>
#include <QVideoSink>
#include <QVBoxLayout>

// Human shapes for the stats list. Values at or below zero mean "not known yet".
static QString formatSize(qint64 bytes)
{
    if (bytes <= 0)
        return QStringLiteral("\u2013");   // en dash: not known yet
    if (bytes >= 1024LL * 1024LL * 1024LL)
        return QString::number(bytes / (1024.0 * 1024.0 * 1024.0), 'f', 1) + " GB";
    if (bytes >= 1024LL * 1024LL)
        return QString::number(bytes / (1024.0 * 1024.0), 'f', 1) + " MB";
    return QString::number(bytes / 1024.0, 'f', 1) + " KB";
}

static QString formatDuration(qint64 ms)
{
    if (ms <= 0)
        return QStringLiteral("\u2013");
    const int totalSeconds = int(ms / 1000);
    const int h = totalSeconds / 3600, m = (totalSeconds % 3600) / 60, s = totalSeconds % 60;
    if (h > 0)
        return QString::asprintf("%d:%02d:%02d", h, m, s);
    return QString::asprintf("%d:%02d", m, s);
}

// Even dimensions: x264 wants width/height divisible by 2 (4:2:0 chroma), so
// scaled/derived resolutions snap to the nearest even size.
static int evenRound(double value)
{
    return qMax<int>(2, int(qRound(value))) & ~1;
}

// Greatest common divisor: factors a W:H ratio down to its shortest form (1920x1080 -> 16:9).
// https://www.geeksforgeeks.org/dsa/program-to-find-gcd-or-hcf-of-two-numbers/
static int gcd(int a, int b)
{
    while (b != 0) { const int r = a % b; a = b; b = r; }
    return a;
}

// The crop's aspect (width / height) from the free-typed fields; 0 while either
// field is empty or not a usable number, i.e. no crop applies.
static double readCropRatio(QLineEdit *width, QLineEdit *height)
{
    bool okW = false, okH = false;
    const double w = width->text().toDouble(&okW);
    const double h = height->text().toDouble(&okH);
    return (!okW || !okH || w <= 0 || h <= 0) ? 0 : w / h;
}

// Turn a decoded frame into a QImage without QVideoFrame::toImage(). On Windows,
// toImage() routes every frame through Qt Multimedia's qImageFromVideoFrame: a
// per-thread D3D11 device, and per frame a full-resolution GPU texture upload,
// shader pass and synchronous readback - whose destroyed VRAM WDDM frees in
// batches, so GPU memory ramps and drops in a sawtooth while the preview plays
// (spilling into system RAM once VRAM is full). The formats the Windows Media
// Foundation sink can deliver are handled here instead: RGB frames are wrapped
// zero-copy (MF's ARGB32/RGB32 are BGRA-ordered bytes in memory - exactly
// QImage's ARGB32/RGBX8888 layout on a little-endian machine), and the 4:2:0 /
// 4:2:2 YUV ones are converted below with the same integer BT.601 constants and
// limited-range handling as Qt's own CPU fallback (qvideoframeconversionhelper.cpp),
// so colors come out identical. Anything else (AYUV, 10-bit, ...) falls back to
// toImage() - untouched behavior for formats that cannot arrive from MF.
static inline int clampByte(int v) { return v > 255 ? 255 : (v < 0 ? 0 : v); }

// One luma sample + the chroma terms of its 2x2 block -> an opaque RGB32 pixel,
// byte-for-byte the arithmetic of Qt's qYUVToARGB32 (including its +128 roundings).
static inline quint32 yuvPixel(int y, int rv, int guv, int bu)
{
    const int yy = (y - 16) * 298;
    return 0xff000000u
            | (quint32(clampByte((yy + rv) >> 8)) << 16)
            | (quint32(clampByte((yy - guv) >> 8)) << 8)
            | quint32(clampByte((yy + bu) >> 8));
}

// The chroma terms shared by one 2x2 luma block (u/v already minus their 128 bias).
static inline void chromaTerms(int uu, int vv, int &rv, int &guv, int &bu)
{
    rv = 409 * vv + 128;
    guv = 100 * uu + 208 * vv + 128;
    bu = 516 * uu + 128;
}

// 4:2:0 planar -> RGB32, two luma rows per chroma row. u/v may be separate planes
// stepped one per chroma sample (I420/YV12) or interleaved in a single plane
// stepped two (NV12: v sits at u + 1). height must be even.
static void yuv420ToRGB32(const uchar *yPlane, int yStride,
                          const uchar *uPlane, int uStride,
                          const uchar *vPlane, int vStride, int uvPixelStride,
                          uchar *out, int width, int height)
{
    for (int row = 0; row < height; row += 2) {
        const uchar *lineY0 = yPlane + row * yStride;
        const uchar *lineY1 = lineY0 + yStride;
        const uchar *lineU = uPlane + (row / 2) * uStride;
        const uchar *lineV = vPlane + (row / 2) * vStride;
        quint32 *out0 = reinterpret_cast<quint32 *>(out + row * width * 4);
        quint32 *out1 = reinterpret_cast<quint32 *>(out + (row + 1) * width * 4);
        for (int i = 0; i < width; i += 2) {
            int rv, guv, bu;
            chromaTerms(lineU[(i / 2) * uvPixelStride] - 128,
                        lineV[(i / 2) * uvPixelStride] - 128, rv, guv, bu);
            out0[i] = yuvPixel(lineY0[i], rv, guv, bu);
            out0[i + 1] = yuvPixel(lineY0[i + 1], rv, guv, bu);
            out1[i] = yuvPixel(lineY1[i], rv, guv, bu);
            out1[i + 1] = yuvPixel(lineY1[i + 1], rv, guv, bu);
        }
    }
}

// UYVY (4:2:2, one U and V per two luma samples, packed U-Y-V-Y) -> RGB32.
static void uyvyToRGB32(const uchar *src, int stride, uchar *out, int width, int height)
{
    for (int row = 0; row < height; ++row) {
        const uchar *line = src + row * stride;
        quint32 *outRow = reinterpret_cast<quint32 *>(out + row * width * 4);
        for (int i = 0; i < width; i += 2) {
            int rv, guv, bu;
            chromaTerms(line[i * 2] - 128, line[i * 2 + 2] - 128, rv, guv, bu);
            outRow[i] = yuvPixel(line[i * 2 + 1], rv, guv, bu);
            outRow[i + 1] = yuvPixel(line[i * 2 + 3], rv, guv, bu);
        }
    }
}

static QImage yuvFrameToImage(const QVideoFrame &frame)
{
    const int width = frame.width();
    const int height = frame.height();
    QImage image(width, height, QImage::Format_RGB32);
    image.fill(Qt::black);   // an odd height's last row has no chroma partner
    QVideoFrame varFrame = frame;   // map()/bits() are non-const; the copy shares the pixels
    if (!varFrame.map(QVideoFrame::ReadOnly))
        return {};
    uchar *out = image.bits();
    const int yStride = varFrame.bytesPerLine(0);
    switch (frame.pixelFormat()) {
    case QVideoFrameFormat::Format_YUV420P:   // planes: Y, U, V
        yuv420ToRGB32(varFrame.bits(0), yStride, varFrame.bits(1), varFrame.bytesPerLine(1),
                      varFrame.bits(2), varFrame.bytesPerLine(2), 1, out, width, height & ~1);
        break;
    case QVideoFrameFormat::Format_YV12:      // planes: Y, V, U (chroma swapped)
        yuv420ToRGB32(varFrame.bits(0), yStride, varFrame.bits(2), varFrame.bytesPerLine(2),
                      varFrame.bits(1), varFrame.bytesPerLine(1), 1, out, width, height & ~1);
        break;
    case QVideoFrameFormat::Format_NV12:      // planes: Y, interleaved UV
        yuv420ToRGB32(varFrame.bits(0), yStride, varFrame.bits(1), varFrame.bytesPerLine(1),
                      varFrame.bits(1) + 1, varFrame.bytesPerLine(1), 2, out, width, height & ~1);
        break;
    case QVideoFrameFormat::Format_UYVY:
        uyvyToRGB32(varFrame.bits(0), yStride, out, width, height);
        break;
    default:
        break;   // unreachable: frameToQImage only calls this for the four above
    }
    varFrame.unmap();
    return image;
}

static QImage frameToQImage(const QVideoFrame &frame)
{
    switch (frame.pixelFormat()) {
    case QVideoFrameFormat::Format_BGRA8888:
    case QVideoFrameFormat::Format_BGRA8888_Premultiplied:
    case QVideoFrameFormat::Format_BGRX8888: {
        QVideoFrame varFrame = frame;   // map()/bits() are non-const; the copy shares the pixels
        if (!varFrame.map(QVideoFrame::ReadOnly))
            return {};
        // The image borrows the mapped frame's bits: the holder keeps the frame
        // (mapped, refcounted) alive for the image's lifetime, and unmaps it
        // when the image goes away.
        struct MappedFrame { QVideoFrame frame; };
        auto *holder = new MappedFrame{varFrame};
        const QImage::Format format =
                frame.pixelFormat() == QVideoFrameFormat::Format_BGRX8888
                ? QImage::Format_RGBX8888
                : (frame.pixelFormat() == QVideoFrameFormat::Format_BGRA8888_Premultiplied
                           ? QImage::Format_ARGB32_Premultiplied
                           : QImage::Format_ARGB32);
        return QImage(varFrame.bits(0), varFrame.width(), varFrame.height(),
                      varFrame.bytesPerLine(0), format,
                      [](void *context) {
                          auto *holder = static_cast<MappedFrame *>(context);
                          holder->frame.unmap();
                          delete holder;
                      },
                      holder);
    }
    case QVideoFrameFormat::Format_YUV420P:
    case QVideoFrameFormat::Format_YV12:
    case QVideoFrameFormat::Format_NV12:
    case QVideoFrameFormat::Format_UYVY:
        return yuvFrameToImage(frame);
    default:
        return frame.toImage();
    }
}

// The preview surface: paints the decoded video frames itself - ordinary 2D
// painting - and over them, while a real crop is in effect, the green lines
// marking the area a centered crop would keep (the frame letterboxed exactly
// like it is shown here). A QVideoWidget on a GPU platform renders its frames
// straight into the window surface at its rect, covering any ordinary widget
// placed above it, so the frames come from the player's sink instead; plain
// painting keeps the compositing the same on every platform.
class PreviewSurface : public QWidget
{
public:
    explicit PreviewSurface(QWidget *parent)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);   // drags pass through to the page
        hide();
    }
    void setFrame(const QImage &frame)
    {
        mFrame = frame;
        update();
    }
    void setCrop(double aspect, bool lines)
    {
        mAspect = aspect;
        mLines = lines;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        if (mFrame.isNull()) {
            p.fillRect(rect(), Qt::black);   // a black box like QVideoWidget, before the first frame
            return;
        }
        // The frame fitted exactly like QVideoWidget shows it by default:
        // letterboxed in the center of this widget.
        const double inA = double(mFrame.width()) / mFrame.height();
        double outA = double(width()) / height();
        int fw = 0, fh = 0;
        if (inA > outA) { fw = width();  fh = int(fw / inA + 0.5); }   // wider: limited by the width
        else            { fh = height(); fw = int(fh * inA + 0.5); }   // taller: limited by the height
        p.fillRect(rect(), Qt::black);
        p.drawImage(QRectF((width() - fw) / 2, (height() - fh) / 2, fw, fh),
                   mFrame, QRectF(mFrame.rect()));
        if (!mLines || mAspect <= 0)
            return;
        double cw = fw, ch = fh;   // the crop: the aspect's centered fit inside the frame
        if (fw / double(fh) > mAspect)
            cw = fh * mAspect;
        else
            ch = fw / mAspect;
        // The lines hug the crop area from outside - offset by half the pen so a
        // stroke touches its edge without ever covering it - and are clipped to
        // the letterboxed frame: a segment that would run into the black margin
        // or off the preview is simply not drawn.
        const qreal halfPen = 1.5;
        p.setClipRect(QRectF((width() - fw) / 2, (height() - fh) / 2, fw, fh));
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor(0, 200, 0), 3));
        const QRectF crop((width() - fw) / 2 + (fw - cw) / 2,
                          (height() - fh) / 2 + (fh - ch) / 2, cw, ch);
        p.drawRect(crop.adjusted(-halfPen, -halfPen, halfPen, halfPen));
    }

private:
    QImage mFrame;
    double mAspect = 0;
    bool mLines = false;
};

// The line to show under Encode when ffmpeg fails: the last stderr line that
// reads like an error, else the last non-empty line at all.
static QString ffmpegErrorMessage(const QString &log)
{
    QString best, fallback;
    for (const QString raw : log.split('\n')) {
        const QString line = raw.trimmed();
        if (line.isEmpty())
            continue;
        fallback = line;
        if (line.toLower().contains("error"))
            best = line;
    }
    if (!best.isEmpty())
        return best;
    return fallback.isEmpty() ? QStringLiteral("ffmpeg failed") : fallback;
}

const int previewWidth = 400;   // the video box, same size as the image converter's preview
const int previewHeight = 225;

// "Video tools" sub-page: title + path box, and a muted, auto-playing, looping
// preview while the box names an .mp4. Navigation (the "Home" button) is owned
// by main.cpp, which renders it above the pages.
VideoToolsPage::VideoToolsPage(QWidget *parent)
    : QWidget(parent)   // the other members carry their = nullptr initializers in the header
{
    setAcceptDrops(true);   // register this widget as a drop target (otherwise no drags are ever offered to it)
    QLabel *content = new QLabel("Video tools", this);
    content->setAlignment(Qt::AlignCenter);

    // The file path box. Dragging a file onto the page fills it (see the
    // drop events below); being a line edit, you can also type/paste a path.
    pathEdit = new QLineEdit(this);
    pathEdit->setPlaceholderText("Drag a file here");

    // Everything below the path box sits in one widget that stays on screen:
    // its fields hold "not known yet" placeholders until a video is loaded.
    videoArea = new QWidget(this);
    videoArea->setObjectName("videoArea");

    // The preview's slot: always occupies the full player size, so nothing below
    // it moves when a video loads or goes away again.
    QWidget *previewSlot = new QWidget(videoArea);
    previewSlot->setObjectName("previewSlot");
    previewSlot->setFixedSize(QSize(previewWidth, previewHeight));
    previewSlot->setAttribute(Qt::WA_TransparentForMouseEvents);   // drags pass through to the page
    QVBoxLayout *slotLayout = new QVBoxLayout(previewSlot);
    slotLayout->setContentsMargins(0, 0, 0, 0);

    // The preview paints its own frames (see the class above): hidden while no
    // video is valid - it would just paint a black box. The player has no mouse
    // UI of its own (no controls by design), so every drag that lands here
    // reaches the page's drop handler instead.
    preview = new PreviewSurface(previewSlot);
    preview->setObjectName("preview");
    preview->setFixedSize(QSize(previewWidth, previewHeight));
    slotLayout->addWidget(preview);
    // The list of stats about the current video, beneath the player: file size,
    // resolution, length.
    stats = new QLabel(videoArea);
    stats->setObjectName("videoStats");
    stats->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    stats->setWordWrap(true);
    stats->setFixedWidth(previewWidth);

    // Beneath the stats: the resolution to encode at — width x height, always in
    // the source's aspect ratio (editing one field moves the other), with the
    // % buttons scaling both from the source. Pre-filled with the source's own
    // size once its metadata arrives; the minimum 2 while no video is loaded.
    resControls = new QWidget(videoArea);
    resControls->setObjectName("resControls");
    QLabel *resLabel = new QLabel("Resolution", resControls);
    widthSpin = new QSpinBox(resControls);
    widthSpin->setObjectName("widthInput");
    widthSpin->setRange(0, 16384);   // no valid video is 0; a fresh spin box starts there
    widthSpin->setSingleStep(2);   // step by 2: the arrows alone can't make it odd
    widthSpin->setFixedWidth(60);
    QLabel *xTimes = new QLabel("x", resControls);
    heightSpin = new QSpinBox(resControls);
    heightSpin->setObjectName("heightInput");
    heightSpin->setRange(0, 16384);
    heightSpin->setSingleStep(2);
    heightSpin->setFixedWidth(widthSpin->width());
    QHBoxLayout *resRow = new QHBoxLayout(resControls);
    resRow->setContentsMargins(0, 0, 0, 0);
    resRow->addWidget(resLabel);
    resRow->addWidget(widthSpin);
    resRow->addWidget(xTimes);
    resRow->addWidget(heightSpin);
    for (const int pct : {100, 75, 50, 25}) {
        QPushButton *scaleButton = new QPushButton(QStringLiteral("%1%").arg(pct), resControls);
        scaleButton->setObjectName(QStringLiteral("scale%1").arg(pct));
        scaleButton->setFixedWidth(47);
        const int p = pct;
        QObject::connect(scaleButton, &QPushButton::clicked, this, [this, p]() { applyScale(p); });
        resRow->addWidget(scaleButton);
    }
    resRow->addStretch();
    QObject::connect(widthSpin, &QSpinBox::valueChanged, this, &VideoToolsPage::onWidthChanged);
    QObject::connect(heightSpin, &QSpinBox::valueChanged, this, &VideoToolsPage::onHeightChanged);

    // Beneath the resolution: the crop - a toggle (like the Pin button) that
    // switches on a centered crop to an entered aspect ratio, applied after the
    // scaling. Off by default; on, the fields and ratio buttons to its right
    // are live. The fields are free-typed decimals, like typed numbers: no arrows.
    cropControls = new QWidget(videoArea);
    cropControls->setObjectName("cropControls");
    cropToggle = new QPushButton("Crop", cropControls);
    cropToggle->setObjectName("cropToggle");
    cropToggle->setCheckable(true);
    cropWidthEdit = new QLineEdit(cropControls);
    cropWidthEdit->setObjectName("cropWidthInput");
    cropWidthEdit->setValidator(new QDoubleValidator(0.0, 1e9, 2, cropWidthEdit));   // decimals, like the value
    cropWidthEdit->setFixedWidth(widthSpin->width());
    QLabel *cropColon = new QLabel(":", cropControls);
    cropHeightEdit = new QLineEdit(cropControls);
    cropHeightEdit->setObjectName("cropHeightInput");
    cropHeightEdit->setValidator(new QDoubleValidator(0.0, 1e9, 2, cropHeightEdit));
    cropHeightEdit->setFixedWidth(cropWidthEdit->width());
    QPushButton *ratio169 = new QPushButton("16:9", cropControls);
    ratio169->setObjectName("cropRatio16x9");
    ratio169->setFixedWidth(45);
    QPushButton *ratio11 = new QPushButton("1:1", cropControls);
    ratio11->setObjectName("cropRatio1x1");
    ratio11->setFixedWidth(ratio169->width());
    QHBoxLayout *cropRow = new QHBoxLayout(cropControls);
    cropRow->setContentsMargins(0, 0, 0, 0);
    cropRow->addWidget(cropToggle);
    cropRow->addWidget(cropWidthEdit);
    cropRow->addWidget(cropColon);
    cropRow->addWidget(cropHeightEdit);
    cropRow->addWidget(ratio169);
    cropRow->addWidget(ratio11);
    cropRow->addStretch();
    // No crop until the toggle is on: fields and ratio buttons start off.
    cropWidthEdit->setText("0");
    cropHeightEdit->setText("0");
    for (QWidget *control : {static_cast<QWidget *>(cropWidthEdit), static_cast<QWidget *>(cropHeightEdit),
                             static_cast<QWidget *>(ratio169), static_cast<QWidget *>(ratio11)})
        control->setEnabled(false);
    QObject::connect(cropToggle, &QPushButton::toggled, this, [this, ratio169, ratio11](bool on) {
        for (QWidget *control : {static_cast<QWidget *>(cropWidthEdit), static_cast<QWidget *>(cropHeightEdit),
                                 static_cast<QWidget *>(ratio169), static_cast<QWidget *>(ratio11)})
            control->setEnabled(on);
        if (!on)   // off: the fields go back to the video's own factored-down aspect (0:0 while none is loaded)
        {
            cropTouched = false;
            const int g = (srcW != 0 && srcH != 0) ? gcd(srcW, srcH) : 1;
            cropSyncing = true;
            cropWidthEdit->setText(QString::number((srcW != 0 && srcH != 0) ? srcW / g : 0));
            cropHeightEdit->setText(QString::number((srcW != 0 && srcH != 0) ? srcH / g : 0));
            cropSyncing = false;
        }
        syncCropOverlay();   // off never shows lines; on may, if the ratio differs
    });
    for (QLineEdit *edit : {cropWidthEdit, cropHeightEdit})
        QObject::connect(edit, &QLineEdit::textChanged, this, [this](const QString &) {
            if (!cropSyncing)
                cropTouched = true;   // a typed value: stop auto-filling from metadata
            syncCropOverlay();
        });
    const auto setRatio = [this](const char *w, const char *h) {
        cropWidthEdit->setText(w);   // textChanged marks it touched and syncs the lines
        cropHeightEdit->setText(h);
    };
    QObject::connect(ratio169, &QPushButton::clicked, this, [setRatio]() { setRatio("16", "9"); });
    QObject::connect(ratio11, &QPushButton::clicked, this, [setRatio]() { setRatio("1", "1"); });

    // Beneath the crop: one CRF field per codec, each over its own button.
    crfControls = new QWidget(videoArea);
    crfControls->setObjectName("crfControls");
    QLabel *crfLabel = new QLabel("CRF", crfControls);
    // A spin box: the up/down arrows step through the CRF values, 0-51 is x264's range.
    h264CrfEdit = new QSpinBox(crfControls);
    h264CrfEdit->setObjectName("crfInput");
    h264CrfEdit->setRange(0, 51);
    h264CrfEdit->setValue(23);   // x264's own default
    h264CrfEdit->setFixedWidth(50);
    QLabel *h264CrfDefaultLabel = new QLabel("(default 23)", crfControls);
    // AV1's CRF is libsvtav1's scale (0-63), not x264's.
    av1CrfEdit = new QSpinBox(crfControls);
    av1CrfEdit->setObjectName("av1CrfInput");
    av1CrfEdit->setRange(0, 63);
    av1CrfEdit->setValue(32);   // the usual starting point on AV1's scale
    av1CrfEdit->setFixedWidth(h264CrfEdit->width());
    QLabel *av1DefaultLabel = new QLabel("(default 32)", crfControls);
    // Two halves, split exactly like the button row below: each field sits over
    // its own "Encode ..." button, left-aligned in its half.
    QHBoxLayout *h264CrfCol = new QHBoxLayout();
    h264CrfCol->addWidget(crfLabel);
    h264CrfCol->addWidget(h264CrfEdit);
    h264CrfCol->addWidget(h264CrfDefaultLabel);
    h264CrfCol->addStretch();
    QHBoxLayout *av1CrfCol = new QHBoxLayout();
    av1CrfCol->addWidget(new QLabel(crfLabel->text(), crfLabel->parentWidget()));
    av1CrfCol->addWidget(av1CrfEdit);
    av1CrfCol->addWidget(av1DefaultLabel);
    av1CrfCol->addStretch();
    QHBoxLayout *crfRow = new QHBoxLayout(crfControls);
    crfRow->setContentsMargins(0, 0, 0, 0);
    crfRow->addLayout(h264CrfCol, 1);
    crfRow->addLayout(av1CrfCol, 1);

    h264EncodeButton = new QPushButton("Encode H.264", videoArea);
    h264EncodeButton->setObjectName("h264EncodeButton");
    av1EncodeButton = new QPushButton("Encode AV1", videoArea);
    av1EncodeButton->setObjectName("av1EncodeButton");
    h264EncodeButton->setEnabled(false);   // both grayed until a video is loaded and no encode runs
    av1EncodeButton->setEnabled(false);
    QHBoxLayout *encodeRow = new QHBoxLayout();
    encodeRow->setContentsMargins(0, 0, 0, 0);
    encodeRow->addWidget(h264EncodeButton, 1);   // each half of the row, under its CRF field above
    encodeRow->addWidget(av1EncodeButton, 1);
    QObject::connect(h264EncodeButton, &QPushButton::clicked, this, [this]() { startEncode(false); });
    QObject::connect(av1EncodeButton, &QPushButton::clicked, this, [this]() { startEncode(true); });

    // The progress row exists only while an encode runs: the bar plus a square X that cancels.
    progressBar = new QProgressBar(this);
    progressBar->setObjectName("progressBar");
    progressBar->setFixedHeight(32);
    cancelButton = new QPushButton("X", this);
    cancelButton->setFixedSize(QSize(32, 32));
    cancelButton->setObjectName("cancelEncode");
    QObject::connect(cancelButton, &QPushButton::clicked, this, [this]() {
        if (encoder) {
            encodeCanceled = true;   // this exit is ours, not an ffmpeg error to show
            encoder->kill();         // the finished handler then removes the partial output
        }
    });
    progressRow = new QWidget(videoArea);
    QHBoxLayout *progressLayout = new QHBoxLayout(progressRow);
    progressLayout->setContentsMargins(0, 0, 0, 0);
    progressLayout->addWidget(progressBar);
    progressLayout->addWidget(cancelButton);
    progressRow->hide();

    // The red conflict line and the finished-encode list, same style as the image converter.
    encodeError = new QLabel(videoArea);
    encodeError->setObjectName("encodeError");
    encodeError->setText("File already exists");
    encodeError->setStyleSheet("color: red;");
    encodeError->hide();
    encodesLabel = new QLabel(videoArea);
    encodesLabel->setObjectName("encodedStats");
    encodesLabel->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    encodesLabel->hide();

    // The video's sound never comes out: the audio is routed to a muted output.
    // (Qt 6.4's QMediaPlayer has no volume/mute of its own.)
    audioOut = new QAudioOutput(this);   // default device
    audioOut->setMuted(true);

    player = new QMediaPlayer(this);
    sink = new QVideoSink(this);   // the frames flow into this, and from it into the preview
    player->setVideoSink(sink);
    // Frames are converted off the GUI thread (see onVideoFrame), and the
    // connection is DIRECT on purpose. The backend emits from its own decoder
    // thread; a queued connection would park every frame in the GUI thread's
    // event queue whenever that thread is busy — and each parked event carries
    // a QVideoFrame pinning a decoder buffer in system RAM, so on a big video
    // the backlog grows into gigabytes. Direct, onVideoFrame runs right there
    // on the decoder thread and only stores the newest frame under a mutex
    // (older pending ones are replaced, never queued). The conversion happens
    // on the converter thread (created here, on this thread, and joined in the
    // destructor), and the converted frame comes back through framePump — a
    // timer, not a posted event: nothing may queue calls onto a page that is
    // being torn down (see the destructor).
    QObject::connect(sink, &QVideoSink::videoFrameChanged, this, &VideoToolsPage::onVideoFrame,
                     Qt::DirectConnection);
    framePump = new QTimer(this);   // the page's child: dies (and stops) with the page
    framePump->setInterval(16);     // ~60 Hz pickup: finer than any video's frame rate
    QObject::connect(framePump, &QTimer::timeout, this, &VideoToolsPage::deliverReadyFrame);
    // The converter thread: created idle here (this thread owns the QThread
    // object); onVideoFrame starts it on the first frame, the destructor joins it.
    converterThread = QThread::create([this]() { convertLoop(); });
    player->setAudioOutput(audioOut);
    player->setLoops(-1);   // play forever: -1 = loop indefinitely

    // Keep the preview in sync with the box no matter what changes it: typing,
    // pasting, or a drop (a drop just sets the text, which fires this too).
    QObject::connect(pathEdit, &QLineEdit::textChanged, this, [this]() { updatePreview(); });

    // The stats list follows whatever the file and the player report: resolution
    // arrives as metadata, length as duration, size is read from disk.
    QObject::connect(player, &QMediaPlayer::metaDataChanged, this, [this]() { refreshStats(); });
    QObject::connect(player, &QMediaPlayer::durationChanged, this, [this](qint64) { refreshStats(); });

    // If the file turns out to be unplayable once playback starts, remove the
    // preview rather than leaving a black box in its place (the controls stay).
    QObject::connect(player, &QMediaPlayer::errorChanged, this, [this]() {
        if (player->error() != QMediaPlayer::NoError)
            preview->hide();
    });

    // The area under the box: preview, stats, CRF field, Encode button, and the
    // encode's conflict/progress/list rows.
    QVBoxLayout *area = new QVBoxLayout(videoArea);
    area->setContentsMargins(0, 0, 0, 0);
    // The column is as wide as its widest row (the resolution controls): center the
    // 400-wide player and, with it, the stats that sit right under it.
    area->addWidget(previewSlot, 0, Qt::AlignHCenter);   // the player's frames (or its reserved space), first under the box
    area->addWidget(stats);         // and the stats list right under the player
    area->addWidget(resControls);  // then the resolution to encode at...
    area->addWidget(cropControls);   // ...the crop toggle + aspect ratio...
    area->addWidget(crfControls);       // ...one CRF field per codec, each over its button...
    area->addLayout(encodeRow);         // ...and the two encode buttons below them
    area->addWidget(encodeError);  // conflict line, hidden unless it has text
    area->addWidget(progressRow);  // progress + cancel, only while encoding
    area->addWidget(encodesLabel); // one "H.264/AV1 CRF n: size" line per finished encode

    QVBoxLayout *center = new QVBoxLayout();
    center->addWidget(content);
    center->addWidget(pathEdit);
    center->addWidget(videoArea);   // everything below the box; it stays on screen, fields hold placeholders

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addLayout(center);      // ...the title + path box (fixed height)...
    layout->addStretch();           // ...and more empty space. Top+bottom => centered.

    // The blue "you can drop here" border: a full-size frame above all the page's
    // content, visible only while a file drag hovers over the page.
    dropBorder = new QFrame(this);
    dropBorder->setStyleSheet("background-color: transparent; border: 3px solid blue;");
    dropBorder->setAttribute(Qt::WA_TransparentForMouseEvents);   // never block clicks/drags underneath it
    dropBorder->hide();

    refreshStats();   // the stats list starts with its "not known yet" values, like a fresh load
}

void VideoToolsPage::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    dropBorder->setGeometry(rect());   // the border frame always covers the whole page
    {
        // The converter scales to this (read under frameMutex by onVideoFrame's
        // thread and the converter): a widget may only be touched from the GUI
        // thread, which this is.
        QMutexLocker lock(&frameMutex);
        previewDpr = preview->devicePixelRatioF();
    }
}

QString VideoToolsPage::filePath() const
{
    return pathEdit->text();
}

// Play whatever .mp4 the path box names (muted, from the start); stop and clear
// the preview for anything else. A file path is handed straight to the player,
// so it starts decoding as soon as the first frames are out — even a big file
// never needs to be read in full before playback begins.
void VideoToolsPage::updatePreview()
{
    const QString path = pathEdit->text();
    const QUrl source = QFileInfo(path).completeSuffix() == QLatin1String("mp4")
                            ? QUrl::fromLocalFile(path) : QUrl();
    if (source == player->source())
        return;   // nothing changed: don't restart the playback

    player->setSource(source);

    // Whatever video loads next starts with no encoded stats of its own; a freshly
    // named file also can't be an overwrite yet. The previous file's resolution
    // is forgotten, so its fields refill from the new video's metadata.
    if (encoder)
        encoder->kill();
    encodedLines.clear();
    encodesLabel->hide();
    encodeError->hide();
    showDimensionError = false;
    encodeCanceled = false;
    srcW = 0;
    srcH = 0;
    resTouched = false;
    // The resolution fields go back to the no-video value (0 x 0) until the new
    // video's metadata (or the user) fills them in.
    resSyncing = true;
    widthSpin->setValue(0);
    heightSpin->setValue(0);
    resSyncing = false;
    // Same for the crop: back to no crop until the new video's own aspect arrives
    // (or the user types one).
    cropTouched = false;
    cropSyncing = true;
    cropWidthEdit->setText("0");
    cropHeightEdit->setText("0");
    cropSyncing = false;
    syncCropOverlay();
    syncControls();

    if (source.isEmpty()) {
        player->stop();
        preview->hide();   // no valid path -> no preview (the controls below stay, with placeholders)
        return;
    }

    preview->show();
    refreshStats();   // file size is known right away; the rest arrives with metadata
    // The GUI-side pickup of converted frames starts here — a QTimer may only be
    // started by its owning thread, and this is it — together with the preview's
    // pixel ratio for the converter to scale to (refreshed on every resize too).
    {
        QMutexLocker lock(&frameMutex);
        previewDpr = preview->devicePixelRatioF();
    }
    framePump->start();
    player->play();   // auto-play from the start, whatever the current position is
}

// The stats list beneath the player: file size, resolution (from the media
// metadata) and length — each as soon as it is known.
void VideoToolsPage::refreshStats()
{
    const QUrl source = player->source();
    const qint64 bytes = source.isLocalFile() ? QFileInfo(source.toLocalFile()).size() : -1;

    const QMediaMetaData meta = player->metaData();
    const QSize resolution = meta.value(QMediaMetaData::Resolution).toSize();
    const qint64 duration = player->duration();   // milliseconds

    if (resolution.isValid()) {
        srcW = resolution.width();
        srcH = resolution.height();
        if (!resTouched) {   // fresh load: prefill the source's own size in both fields
            resSyncing = true;
            widthSpin->setValue(srcW);
            heightSpin->setValue(srcH);
            resSyncing = false;
            checkDimensionError();   // sources with odd dimensions say so as well
        }
        if (!cropTouched) {   // fresh load: the crop ratio starts at the source's own aspect, factored down (1920x1080 -> 16:9)
            const int g = gcd(srcW, srcH);
            cropSyncing = true;
            cropWidthEdit->setText(QString::number(srcW / g));
            cropHeightEdit->setText(QString::number(srcH / g));
            cropSyncing = false;
        }
    }

    const QString resolutionText =
        resolution.isValid() ? QStringLiteral("%1 \u00d7 %2").arg(resolution.width()).arg(resolution.height())
                             : QStringLiteral("\u2013");
    stats->setText(QStringLiteral("Size: %1\nResolution: %2\nLength: %3")
                       .arg(formatSize(bytes), resolutionText, formatDuration(duration)));
    syncCropOverlay();   // a new metadata resolution can open or close the green lines
}

// The green lines over the preview: visible only while a real crop is in effect -
// the toggle on, a usable ratio typed, and an aspect that differs from the
// video's own (the equal case crops nothing, so there is nothing to mark).
void VideoToolsPage::syncCropOverlay()
{
    const double aspect = readCropRatio(cropWidthEdit, cropHeightEdit);
    const double srcAspect = (srcW != 0 && srcH != 0) ? double(srcW) / srcH : 0;
    preview->setCrop(aspect, cropToggle->isChecked() && aspect > 0
                     && srcAspect > 0 && !qFuzzyCompare(aspect, srcAspect));
}

// The window tears sub-pages down on the way back to Home: the QProcess dies
// (and kills) with the page, and its finished signal would fire right into a
// half-destroyed page — detach it first, then remove the partial output.
VideoToolsPage::~VideoToolsPage()
{
    // Cut the frame feed first: the player (and the sink) are children, so they
    // only die after this destructor returns — until then the backend may still
    // emit frames from its decoder thread, and the connection is DIRECT: a call
    // landing on a half-destroyed page is a use-after-free. Detaching the
    // connection here closes that window for calls not already in flight.
    QObject::disconnect(sink, &QVideoSink::videoFrameChanged, this, nullptr);
    // Then stop the converter, taking frameMutex on the way: stopConverter locks
    // it, so any onVideoFrame call that slipped past the disconnect finishes
    // before the page's members start going away. After this returns, nothing
    // outside the page can reach its members any more — the connection is gone
    // and the converter thread has exited (it never posts events of its own;
    // the pickup is framePump's timer, which dies with the page).
    stopConverter();
    if (encoder != nullptr) {
        encoder->disconnect(this);
        QFile::remove(encodeTarget);
    }
}

// A decoded frame arrived — on the backend's own decoder thread, the connection
// being direct (see the constructor): remember it as the one to show, and start
// the converter thread if this is the first frame. Nothing here touches a
// widget — the pending frame is only a refcounted copy, and when a newer frame
// lands while the previous one is still converting, it replaces the pending one
// instead of queueing behind it, so even a huge video can't grow a backlog of
// frames, in the event queue or anywhere else. framePump is deliberately not
// touched: a QTimer may only be started by its owning thread, and updatePreview
// starts it there when a video loads.
void VideoToolsPage::onVideoFrame(const QVideoFrame &frame)
{
    QMutexLocker lock(&frameMutex);
    if (converterStopped)
        return;   // the page is being torn down: nothing left to convert for
    pendingFrame = frame;
    hasPendingFrame = true;
    if (!converterStarted) {   // the first frame ever: set the converter going
        converterStarted = true;
        converterThread->start();   // QThread::start is safe from any thread
    }
    frameWake.wakeOne();
}

// The converter thread's loop: take the pending frame, convert it to RGB and
// downscale it to the preview's size — pixel-ratio aware, so a HiDPI preview
// stays crisp — and hand the small image back to the preview for a cheap blit.
// All of this per-frame heavy lifting (the conversion, the full-resolution
// scale) happens here instead of on the GUI thread; frames left pending while
// a conversion runs are simply replaced by newer ones (see onVideoFrame).
void VideoToolsPage::convertLoop()
{
    for (;;) {
        QVideoFrame frame;
        qreal dpr;
        {
            QMutexLocker lock(&frameMutex);
            while (!hasPendingFrame && !converterStopped)
                frameWake.wait(&frameMutex);
            if (converterStopped)
                return;
            frame = pendingFrame;
            hasPendingFrame = false;
            dpr = previewDpr;
        }
        // frameToQImage, not toImage(): on Windows toImage() would round-trip
        // every frame through the GPU (see its comment) - the VRAM sawtooth.
        QImage image = frameToQImage(frame);
        if (image.isNull())
            continue;
        const QImage small = image.scaled(QSize(qRound(previewWidth * dpr), qRound(previewHeight * dpr)),
                                          Qt::KeepAspectRatio, Qt::SmoothTransformation);
        // Hand it over for the GUI thread to pick up (deliverReadyFrame, on the
        // framePump timer). No posted event: a converter that queues calls onto
        // the page would race the page's destruction — this hand-over cannot.
        // An undelivered frame is simply replaced by the next one.
        QMutexLocker lock(&frameMutex);
        readyFrame = small;
        hasReadyFrame = true;
    }
}

// The GUI-side pickup (framePump's timeout): take whatever the converter has
// produced since the last tick and show it. Refcounted copy out, then paint.
void VideoToolsPage::deliverReadyFrame()
{
    QImage image;
    {
        QMutexLocker lock(&frameMutex);
        if (!hasReadyFrame)
            return;
        image = readyFrame;
        hasReadyFrame = false;
    }
    preview->setFrame(image);
}

// Destruction: stop the converter and wait for it to exit, before any member
// goes away (the pages are torn down on every return to Home).
void VideoToolsPage::stopConverter()
{
    {
        QMutexLocker lock(&frameMutex);
        converterStopped = true;
        hasPendingFrame = false;
    }
    frameWake.wakeAll();
    if (converterThread != nullptr) {
        if (converterThread->isRunning())   // never started: nothing to wait for
            converterThread->wait();
        delete converterThread;   // the constructor's thread: deleted where created
        converterThread = nullptr;
    }
}

// Encode the loaded video at the entered resolution and CRF with ffmpeg, next
// to it as <name>_<W>x<H>_crf<N>.mp4 — never overwritten. While encoding: the
// progress bar follows ffmpeg's reported time and the X button kills the
// process; whatever finishes (done, canceled, or failed) lands in the "CRF n:
// size" list beneath.
void VideoToolsPage::startEncode(bool av1)
{
    if (encoder != nullptr)
        return;   // one encode at a time

    const QString path = pathEdit->text();
    const int crf = av1 ? av1CrfEdit->value() : h264CrfEdit->value();
    const int width = widthSpin->value();
    const int height = heightSpin->value();
    // The crop, while toggled on with usable fields: a centered cut to the entered
    // aspect after the scaling. The resolution controls still name the size before
    // it; what leaves the encoder is this - and that is what the file name carries.
    const double cropAspect = cropToggle->isChecked() ? readCropRatio(cropWidthEdit, cropHeightEdit) : 0;
    int outW = width, outH = height;
    if (cropAspect > 0) {
        outW = evenRound(qMin(double(width), double(height) * cropAspect));
        outH = evenRound(qMin(double(height), double(width) / cropAspect));
    }
    const QFileInfo info(path);
    const QString target = QDir(info.absolutePath())
                               .filePath(info.completeBaseName() +
                                         QStringLiteral("_%1x%2_crf%3.mp4").arg(outW).arg(outH).arg(crf));
    if (QFileInfo::exists(target)) {   // never overwrite: same error as the image converter
        encodeError->setText("File already exists");
        encodeError->show();
        showDimensionError = false;
        return;
    }
    if (width % 2 != 0 || height % 2 != 0) {   // odd dimensions can't be encoded: refuse before ffmpeg
        checkDimensionError();
        return;
    }
    encodeError->hide();
    showDimensionError = false;

    const qint64 totalMs = player->duration();   // known: the button is only clickable with a video loaded
    encodeCanceled = false;
    ffmpegLog.clear();
    encoder = new QProcess(this);
    QObject::connect(encoder, &QProcess::readyReadStandardError, this, [this, totalMs]() {
        const QByteArray err = encoder->readAllStandardError();
        ffmpegLog += QString::fromUtf8(err);
        static QRegularExpression timeRe(QStringLiteral("time=(\\d+):(\\d+):(\\d+)\\.(\\d{2})"));
        double seconds = 0;   // the last time= in ffmpeg's output is the current position
        for (auto it = timeRe.globalMatch(err); it.hasNext();) {
            const auto m = it.next();
            seconds = m.captured(1).toDouble() * 3600 + m.captured(2).toDouble() * 60
                      + m.captured(3).toDouble() + m.captured(4).toDouble() / 100;
        }
        if (seconds > 0 && totalMs > 0) {
            const double pct = seconds * 1000.0 / totalMs * 100;
            progressBar->setValue(int(qBound(0.0, pct, 100.0)));
        }
    });
    QObject::connect(encoder, &QProcess::finished, this, [this, target, crf, av1](int code, QProcess::ExitStatus) {
        const bool canceled = encodeCanceled;
        encoder->deleteLater();
        encoder = nullptr;
        if (code == 0) {
            encodedLines.append(QStringLiteral("%1 CRF %2: %3")
                                    .arg(av1 ? "AV1" : "H.264", QString::number(crf))
                                    .arg(formatSize(QFileInfo(target).size())));
            encodesLabel->setText(encodedLines.join('\n'));
            encodesLabel->show();
            encodeTarget.clear();   // the file is a finished encode, not a partial
        } else {
            QFile::remove(target);   // canceled/failed: a partial file would block the next run
            encodeTarget.clear();
            if (!canceled) {         // a failed encode says what went wrong, under Encode
                encodeError->setText(ffmpegErrorMessage(ffmpegLog));
                encodeError->show();
                showDimensionError = false;
            }
        }
        progressRow->hide();
        syncControls();
    });

    QStringList args;
    QString vf = QStringLiteral("scale=%1:%2").arg(width).arg(height);
    if (cropAspect > 0)   // crop after the scaling; with only w/h, ffmpeg centers it
        vf += QStringLiteral(",crop=%1:%2").arg(outW).arg(outH);
    args << "-y" << "-i" << path
         << "-vf" << vf;
    if (av1)   // AV1: libsvtav1 at that CRF (its own 0-63 scale), 8-bit like the sources here
        args << "-c:v" << "libsvtav1" << "-preset" << "6" << "-crf" << QString::number(crf)
            << "-pix_fmt" << "yuv420p";
    else
        args << "-c:v" << "libx264" << "-crf" << QString::number(crf);
    args << "-c:a" << "copy" << target;
    encodeTarget = target;   // the page's destructor removes it if we die mid-encode
    encoder->start("ffmpeg", args);
    progressBar->setValue(0);
    progressRow->show();
    syncControls();
}

// One of the resolution fields changed: the other follows, keeping the source's
// aspect ratio. The guard stops the programmatic setting from bouncing back.
void VideoToolsPage::onWidthChanged(int width)
{
    if (resSyncing || srcW == 0 || srcH == 0)
        return;
    resSyncing = true;
    widthSpin->setSingleStep(width % 2 != 0 ? 1 : 2);   // odd: one nudge of the arrow gets back to even
    heightSpin->setValue(width == 0 ? 0 : evenRound(width * double(srcH) / srcW));   // 0 mirrors 0 (evenRound's floor is 2)
    resSyncing = false;
    resTouched = true;
    checkDimensionError();   // a manual odd width shows the error under Encode
}

void VideoToolsPage::onHeightChanged(int height)
{
    if (resSyncing || srcW == 0 || srcH == 0)
        return;
    resSyncing = true;
    heightSpin->setSingleStep(height % 2 != 0 ? 1 : 2);
    widthSpin->setValue(height == 0 ? 0 : evenRound(height * double(srcW) / srcH));
    resSyncing = false;
    resTouched = true;
    checkDimensionError();
}

// The 100% / 75% / 50% / 25% buttons: both fields to that share of the source, even.
void VideoToolsPage::applyScale(int percent)
{
    if (srcW == 0 || srcH == 0)
        return;   // no metadata yet: nothing to scale from
    resSyncing = true;
    widthSpin->setValue(evenRound(srcW * percent / 100.0));
    heightSpin->setValue(evenRound(srcH * percent / 100.0));
    resSyncing = false;
    resTouched = true;
    checkDimensionError();
}

// Odd width or height can't be encoded: say so in red under Encode for as long
// as it lasts — the message goes away again once both fields are even.
void VideoToolsPage::checkDimensionError()
{
    const bool odd = srcW != 0 && srcH != 0
                     && (widthSpin->value() % 2 != 0 || heightSpin->value() % 2 != 0);
    if (odd) {
        encodeError->setText("Width and height must be even");
        encodeError->show();
        showDimensionError = true;
    } else if (showDimensionError) {
        encodeError->hide();
        encodeError->setText("File already exists");   // back to the default message
        showDimensionError = false;
    }
}

void VideoToolsPage::syncControls()
{
    const bool idle = encoder == nullptr;
    // Both encodes only while a preview is actually valid: a video loaded and
    // playing without error. (During an encode both are off anyway: not idle.)
    const bool canEncode = idle && !player->source().isEmpty()
                           && player->error() == QMediaPlayer::NoError;
    h264EncodeButton->setEnabled(canEncode);
    av1EncodeButton->setEnabled(canEncode);
    pathEdit->setEnabled(idle);   // don't switch the video out from under a running encode
}

// A drag hovers over the page: accept it if it carries file URLs,
// and show the blue border for as long as the hover lasts.
void VideoToolsPage::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
        dropBorder->show();
        dropBorder->raise();   // paint above every other child, so nothing covers the border
    }
}

void VideoToolsPage::dragLeaveEvent(QDragLeaveEvent *)
{
    dropBorder->hide();
}

// The drag ended on the page: take the first file's path into the box. Setting
// the text is enough — textChanged keeps the preview in sync (updatePreview).
void VideoToolsPage::dropEvent(QDropEvent *event)
{
    const QList<QUrl> urls = event->mimeData()->urls();
    if (!urls.isEmpty()) {
        const QString path = urls.first().toLocalFile();
        if (!path.isEmpty())
            pathEdit->setText(path);
    }
    dropBorder->hide();   // the drop ended the hover: clear the border
}
