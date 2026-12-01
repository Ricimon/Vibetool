#include "video_tools.h"

#include <QAudioOutput>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDir>
#include <QDropEvent>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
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
#include <QVideoWidget>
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

const int previewWidth = 380;   // the video box, same size as the image converter's preview
const int previewHeight = 200;

// "Video tools" sub-page: title + path box, and a muted, auto-playing, looping
// preview while the box names an .mp4. Navigation (the "Home" button) is owned
// by main.cpp, which renders it above the pages.
VideoToolsPage::VideoToolsPage(QWidget *parent)
    : QWidget(parent), pathEdit(nullptr), audioOut(nullptr), player(nullptr), videoArea(nullptr),
      video(nullptr), stats(nullptr), crfControls(nullptr), crfEdit(nullptr), encodeButton(nullptr),
      progressRow(nullptr), progressBar(nullptr),
      cancelButton(nullptr), encodeError(nullptr), encodesLabel(nullptr), encoder(nullptr), dropBorder(nullptr)
{
    setAcceptDrops(true);   // register this widget as a drop target (otherwise no drags are ever offered to it)
    QLabel *content = new QLabel("Video tools", this);
    content->setAlignment(Qt::AlignCenter);

    // The file path box. Dragging a file onto the page fills it (see the
    // drop events below); being a line edit, you can also type/paste a path.
    pathEdit = new QLineEdit(this);
    pathEdit->setPlaceholderText("Drag a file here");

    // Everything below the path box sits in one widget so the whole area can be
    // shown/hidden as a unit: no valid video -> no preview, stats or encode UI.
    videoArea = new QWidget(this);
    videoArea->setObjectName("videoArea");

    // The preview plays into this widget; the player decodes next to it.
    video = new QVideoWidget(videoArea);
    video->setFixedSize(QSize(previewWidth, previewHeight));
    // The player has no mouse UI of its own (no controls by design): let every drag
    // that lands on it reach the page's drop handler instead.
    video->setAttribute(Qt::WA_TransparentForMouseEvents);
    // The list of stats about the current video, beneath the player: file size,
    // resolution, length.
    stats = new QLabel(videoArea);
    stats->setObjectName("videoStats");
    stats->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    stats->setWordWrap(true);
    stats->setFixedWidth(previewWidth);

    // Beneath the stats: the CRF the "Encode" button re-encodes at, and the
    // button itself.
    crfControls = new QWidget(videoArea);
    crfControls->setObjectName("crfControls");
    // A spin box: the up/down arrows step through the CRF values, 0-51 is x264's range.
    crfEdit = new QSpinBox(crfControls);
    crfEdit->setObjectName("crfInput");
    crfEdit->setRange(0, 51);
    crfEdit->setValue(23);   // x264's own default
    crfEdit->setFixedWidth(80);
    QLabel *crfLabel = new QLabel("CRF", crfControls);
    QLabel *crfDefaultLabel = new QLabel("(default 23)", crfControls);
    QHBoxLayout *crfRow = new QHBoxLayout(crfControls);
    crfRow->addWidget(crfLabel);
    crfRow->addWidget(crfEdit);
    crfRow->addWidget(crfDefaultLabel);
    crfRow->addStretch();   // keep "CRF [n]" together, left-aligned like the stats above

    encodeButton = new QPushButton("Encode", videoArea);
    encodeButton->setObjectName("encodeButton");
    encodeButton->setEnabled(false);   // grayed until a video is loaded and no encode runs
    QObject::connect(encodeButton, &QPushButton::clicked, this, [this]() { startEncode(); });

    // The progress row exists only while an encode runs: the bar plus a square X that cancels.
    progressBar = new QProgressBar(this);
    progressBar->setObjectName("progressBar");
    progressBar->setFixedHeight(32);
    cancelButton = new QPushButton("X", this);
    cancelButton->setFixedSize(QSize(32, 32));
    cancelButton->setObjectName("cancelEncode");
    QObject::connect(cancelButton, &QPushButton::clicked, this, [this]() {
        if (encoder)
            encoder->kill();   // the finished handler then removes the partial output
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
    player->setVideoOutput(video);
    player->setAudioOutput(audioOut);
    player->setLoops(-1);   // play forever: -1 = loop indefinitely

    // Keep the preview in sync with the box no matter what changes it: typing,
    // pasting, or a drop (a drop just sets the text, which fires this too).
    QObject::connect(pathEdit, &QLineEdit::textChanged, this, [this]() { updatePreview(); });

    // The stats list follows whatever the file and the player report: resolution
    // arrives as metadata, length as duration, size is read from disk.
    QObject::connect(player, &QMediaPlayer::metaDataChanged, this, [this]() { refreshStats(); });
    QObject::connect(player, &QMediaPlayer::durationChanged, this, [this](qint64) { refreshStats(); });

    // If the file turns out to be unplayable once playback starts, remove the whole
    // area rather than leaving a black box in its place.
    QObject::connect(player, &QMediaPlayer::errorChanged, this, [this]() {
        if (player->error() != QMediaPlayer::NoError)
            videoArea->hide();
    });

    // The area under the box: preview, stats, CRF field, Encode button, and the
    // encode's conflict/progress/list rows.
    QVBoxLayout *area = new QVBoxLayout(videoArea);
    area->addWidget(video);       // the player's frames, first under the box
    area->addWidget(stats);       // and the stats list right under the player
    area->addWidget(crfControls); // then the CRF field...
    area->addWidget(encodeButton);   // ...and its Encode button
    area->addWidget(encodeError);    // conflict line, hidden unless it has text
    area->addWidget(progressRow);    // progress + cancel, only while encoding
    area->addWidget(encodesLabel);   // one "CRF n: size" line per finished encode

    QVBoxLayout *center = new QVBoxLayout();
    center->addWidget(content);
    center->addWidget(pathEdit);
    center->addWidget(videoArea);   // everything below the box, as one unit
    videoArea->hide();              // nothing under the box until a video is named

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addLayout(center);      // ...the title + path box (fixed height)...
    layout->addStretch();           // ...and more empty space. Top+bottom => centered.

    // The blue "you can drop here" border: a full-size frame above all the page's
    // content, visible only while a file drag hovers over the page.
    dropBorder = new QFrame(this);
    dropBorder->setStyleSheet("background-color: transparent; border: 3px solid blue;");
    dropBorder->setAttribute(Qt::WA_TransparentForMouseEvents);   // never block clicks/drags underneath it
    dropBorder->hide();
}

void VideoToolsPage::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    dropBorder->setGeometry(rect());   // the border frame always covers the whole page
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
    // named file also can't be an overwrite yet.
    if (encoder)
        encoder->kill();
    encodedLines.clear();
    encodesLabel->hide();
    encodeError->hide();
    syncControls();

    if (source.isEmpty()) {
        player->stop();
        videoArea->hide();   // no valid path -> nothing under the box: no preview, stats or encode UI
        return;
    }

    videoArea->show();
    refreshStats();   // file size is known right away; the rest arrives with metadata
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

    const QString resolutionText =
        resolution.isValid() ? QStringLiteral("%1 \u00d7 %2").arg(resolution.width()).arg(resolution.height())
                             : QStringLiteral("\u2013");
    stats->setText(QStringLiteral("Size: %1\nResolution: %2\nLength: %3")
                       .arg(formatSize(bytes), resolutionText, formatDuration(duration)));
}

// Encode the loaded video at the entered CRF with ffmpeg, next to it as
// <name>_crf<N>.mp4 — never overwritten. While encoding: the progress bar follows
// ffmpeg's reported time and the X button kills the process; whatever finishes
// (done, canceled, or failed) lands in the "CRF n: size" list beneath.
void VideoToolsPage::startEncode()
{
    if (encoder != nullptr)
        return;   // one encode at a time

    const QString path = pathEdit->text();
    const int crf = crfEdit->value();
    const QFileInfo info(path);
    const QString target =
        QDir(info.absolutePath()).filePath(info.completeBaseName() + QStringLiteral("_crf%1.mp4").arg(crf));
    if (QFileInfo::exists(target)) {   // never overwrite: same error as the image converter
        encodeError->show();
        return;
    }
    encodeError->hide();

    const qint64 totalMs = player->duration();   // known: the button is only clickable with a video loaded
    encoder = new QProcess(this);
    QObject::connect(encoder, &QProcess::readyReadStandardError, this, [this, totalMs]() {
        static QRegularExpression timeRe(QStringLiteral("time=(\\d+):(\\d+):(\\d+)\\.(\\d{2})"));
        double seconds = 0;   // the last time= in ffmpeg's output is the current position
        for (auto it = timeRe.globalMatch(encoder->readAllStandardError()); it.hasNext();) {
            const auto m = it.next();
            seconds = m.captured(1).toDouble() * 3600 + m.captured(2).toDouble() * 60
                      + m.captured(3).toDouble() + m.captured(4).toDouble() / 100;
        }
        if (seconds > 0 && totalMs > 0) {
            const double pct = seconds * 1000.0 / totalMs * 100;
            progressBar->setValue(int(qBound(0.0, pct, 100.0)));
        }
    });
    QObject::connect(encoder, &QProcess::finished, this, [this, target, crf](int code, QProcess::ExitStatus) {
        encoder->deleteLater();
        encoder = nullptr;
        if (code == 0) {
            encodedLines.append(QStringLiteral("CRF %1: %2").arg(crf).arg(formatSize(QFileInfo(target).size())));
            encodesLabel->setText(encodedLines.join('\n'));
            encodesLabel->show();
        } else {
            QFile::remove(target);   // canceled/failed: a partial file would block the next run
        }
        progressRow->hide();
        syncControls();
    });

    encoder->start("ffmpeg", {"-y", "-i", path, "-c:v", "libx264", "-crf", QString::number(crf),
                              "-c:a", "copy", target});
    progressBar->setValue(0);
    progressRow->show();
    syncControls();
}

void VideoToolsPage::syncControls()
{
    const bool idle = encoder == nullptr;
    encodeButton->setEnabled(idle && !player->source().isEmpty());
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
