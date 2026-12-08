#pragma once

#include <QString>
#include <QStringList>
#include <QWidget>

class QDragEnterEvent;
class QDragLeaveEvent;
class QDropEvent;
class QResizeEvent;

// "Video tools" sub-page. A path box sits in the middle of the page; drop a
// file on it (or type/paste a path) and, if it is an .mp4, the video plays
// below the box — muted, auto-playing, looping at the end. Only .mp4 is
// supported for now; anything else leaves the preview empty (no black box).
// Everything below the path box — the preview, size / resolution / length
// stats, a CRF field per codec, and "Encode H.264" / "Encode AV1" buttons
// that re-encode the video at the entered resolution and CRF with ffmpeg into
// <name>_<W>x<H>_crf<N>.mp4 next to the original (progress bar + X while it
// runs, one "H.264 CRF n: size" / "AV1 CRF n: size" line per finished encode)
// — is one widget that stays
// on screen always: its
// fields show "not known yet" values (en dashes in the stats, 0 x 0 in
// width/height) until a valid video loads, and Encode is only enabled while
// a preview actually plays. The
// preview's space itself is reserved either way, so the rows beneath never
// move when a video loads or goes away.
class QAudioOutput;
class QFrame;
class QLabel;
class QLineEdit;
class QMediaPlayer;
class QProcess;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QVideoSink;

class PreviewSurface;   // the preview that paints its frames and the crop lines itself, built in video_tools.cpp

class VideoToolsPage : public QWidget
{
    Q_OBJECT

public:
    explicit VideoToolsPage(QWidget *parent = nullptr);
    ~VideoToolsPage();

    QString filePath() const;   // path currently in the box (empty until a file is dropped)

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;   // "a file can be dropped here"
    void dragLeaveEvent(QDragLeaveEvent *event) override;   // the drag left the page
    void dropEvent(QDropEvent *event) override;             // the file actually lands
    void resizeEvent(QResizeEvent *event) override;         // keep the border frame full-size

private:
    void updatePreview();   // play what the box names (if it is an .mp4), or stop
    void refreshStats();    // fill the stats list from the current file + player
    void startEncode(bool av1);   // encode the loaded video at the entered CRF, next to it
    void syncControls();   // Enable/Disable state of Encode / Path box relative to the running encode
    void onWidthChanged(int width);   // either resolution field changed: keep the source's aspect ratio
    void onHeightChanged(int height);
    void applyScale(int percent);   // set both fields to <percent>% of the source, even-rounded
    void syncCropOverlay();   // the green lines over the preview: visible while a real crop is in effect
    void checkDimensionError();   // odd width/height -> the red line under Encode (even again -> gone)

    QLineEdit *pathEdit = nullptr;
    QAudioOutput *audioOut = nullptr;   // The sound of the video is routed here — muted, so it never comes out loud
    QMediaPlayer *player = nullptr;   // owns playback; its frames flow through `sink` into the preview
    QWidget *videoArea = nullptr;   // everything below the path box; always on screen (fields hold placeholders)
    PreviewSurface *preview = nullptr;   // the preview: paints the video's frames and crop lines itself — hidden while no video is valid
    QLabel *stats = nullptr;          // size / resolution / length list beneath the player
    QWidget *resControls = nullptr;   // the "Resolution [w] x [h] 100% 75% 50% 25%" row above the CRF field
    QSpinBox *widthSpin = nullptr;   // 0 x 0 until a valid video loads (or a value is typed)
    QSpinBox *heightSpin = nullptr;
    int srcW = 0, srcH = 0;    // source video's W x H (from metadata), aspect anchor for both fields
    bool resTouched = false;   // the user (or a %) changed the fields: stop auto-filling from metadata
    QWidget *cropControls = nullptr;   // the "Crop [w] : [h] 16:9 1:1" row beneath the resolution
    QPushButton *cropToggle = nullptr;   // toggle, like the Pin button: on -> the crop fields to its right are live
    QLineEdit *cropWidthEdit = nullptr;   // the crop aspect's width / height: free-typed decimals, no arrows
    QLineEdit *cropHeightEdit = nullptr;
    bool cropTouched = false;   // the user (or a ratio button) changed the fields: stop auto-filling from metadata
    bool cropSyncing = false;   // a field is being set programmatically: don't mark it touched
    QVideoSink *sink = nullptr;   // the player's frame source; feeds the preview
    bool resSyncing = false;   // one field is being set programmatically: don't recompute back
    bool showDimensionError = false;   // the red line currently carries the even-dimension message
    bool encodeCanceled = false;   // this encode's exit is a user cancel, not an ffmpeg error
    QString ffmpegLog;         // stderr of the running encode, for showing its errors under Encode
    QWidget *crfControls = nullptr;   // the "CRF [n] ... [n]" row: one field per codec, over its button
    QSpinBox *h264CrfEdit = nullptr;   // H.264 CRF: x264's range 0-51, steppable up/down
    QSpinBox *av1CrfEdit = nullptr;   // AV1 CRF: libsvtav1's scale 0-63
    QPushButton *h264EncodeButton = nullptr;   // re-encode the loaded video at that resolution + CRF (H.264)
    QPushButton *av1EncodeButton = nullptr;   // same, but with AV1 (libsvtav1)
    QWidget *progressRow = nullptr;   // progress bar + square X (cancel), shown only while encoding
    QProgressBar *progressBar = nullptr;
    QPushButton *cancelButton = nullptr;   // kills the running encode
    QLabel *encodeError = nullptr;   // red "File already exists" — same as image converter's save error
    QLabel *encodesLabel = nullptr;   // one line per finished encode: "<codec> CRF n: size"
    QProcess *encoder = nullptr;      // the running ffmpeg, null when idle
    QString encodeTarget;   // its output: removed on failure/cancel — and if the page dies mid-encode
    QStringList encodedLines;   // lines for encodesLabel, cleared when a new video is loaded
    QFrame *dropBorder = nullptr;    // blue frame drawn above everything while a drag hovers (hidden otherwise)
};
