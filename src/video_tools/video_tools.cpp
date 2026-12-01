#include "video_tools.h"

#include <QAudioOutput>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QMediaMetaData>
#include <QMediaPlayer>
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
    : QWidget(parent), pathEdit(nullptr), audioOut(nullptr), player(nullptr), video(nullptr),
      stats(nullptr), dropBorder(nullptr)
{
    setAcceptDrops(true);   // register this widget as a drop target (otherwise no drags are ever offered to it)
    QLabel *content = new QLabel("Video tools", this);
    content->setAlignment(Qt::AlignCenter);

    // The file path box. Dragging a file onto the page fills it (see the
    // drop events below); being a line edit, you can also type/paste a path.
    pathEdit = new QLineEdit(this);
    pathEdit->setPlaceholderText("Drag a file here");

    // The preview plays into this widget; the player decodes next to it.
    video = new QVideoWidget(this);
    video->setFixedSize(QSize(previewWidth, previewHeight));
    video->hide();   // no path yet -> no preview: an empty QVideoWidget would just paint a black box
    // The player has no mouse UI of its own (no controls by design): let every drag
    // that lands on it reach the page's drop handler instead.
    video->setAttribute(Qt::WA_TransparentForMouseEvents);
    // The list of stats about the current video, beneath the player: file size,
    // resolution, length, bitrate. Shown only while a valid path is previewed.
    stats = new QLabel(this);
    stats->setObjectName("videoStats");
    stats->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    stats->setWordWrap(true);
    stats->setFixedWidth(previewWidth);
    stats->hide();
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
    // and bitrate arrive as metadata, length as duration, size is read from disk.
    QObject::connect(player, &QMediaPlayer::metaDataChanged, this, [this]() { refreshStats(); });
    QObject::connect(player, &QMediaPlayer::durationChanged, this, [this](qint64) { refreshStats(); });

    // If the file turns out to be unplayable once playback starts, remove the
    // preview and its stats rather than leaving a black box in their place.
    QObject::connect(player, &QMediaPlayer::errorChanged, this, [this]() {
        if (player->error() != QMediaPlayer::NoError) {
            video->hide();
            stats->hide();
        }
    });

    QVBoxLayout *center = new QVBoxLayout();
    center->addWidget(content);
    center->addWidget(pathEdit);
    center->addWidget(video);    // beneath the path box, per layout order
    center->addWidget(stats);    // and the stats list right under the player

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

    if (source.isEmpty()) {
        player->stop();
        video->hide();   // no valid path -> there is simply no preview
        stats->hide();
        return;
    }

    video->show();
    stats->show();
    refreshStats();   // file size is known right away; the rest arrives with metadata
    player->play();   // auto-play from the start, whatever the current position is
}

// The stats list beneath the player. Bitrate is taken from the media metadata
// when the backend reports one (the Windows backend does); otherwise it is
// computed as the whole-file average (size / length), which is always available.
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
