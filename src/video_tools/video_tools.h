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
// stats, Resolution + CRF fields, and an "Encode" button that re-encodes the
// video at that resolution and CRF with ffmpeg into <name>_<W>x<H>_crf<N>.mp4
// next to the original (progress bar + X while it runs, one "CRF n: size"
// line per finished encode) — is one widget that stays on screen always: its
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
class QVideoWidget;

class VideoToolsPage : public QWidget
{
    Q_OBJECT

public:
    explicit VideoToolsPage(QWidget *parent = nullptr);

    QString filePath() const;   // path currently in the box (empty until a file is dropped)

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;   // "a file can be dropped here"
    void dragLeaveEvent(QDragLeaveEvent *event) override;   // the drag left the page
    void dropEvent(QDropEvent *event) override;             // the file actually lands
    void resizeEvent(QResizeEvent *event) override;         // keep the border frame full-size

private:
    void updatePreview();   // play what the box names (if it is an .mp4), or stop
    void refreshStats();    // fill the stats list from the current file + player
    void startEncode();     // encode the loaded video at the entered CRF, next to it
    void syncControls();   // Enable/Disable state of Encode / Path box relative to the running encode
    void onWidthChanged(int width);   // either resolution field changed: keep the source's aspect ratio
    void onHeightChanged(int height);
    void applyScale(int percent);   // set both fields to <percent>% of the source, even-rounded
    void checkDimensionError();   // odd width/height -> the red line under Encode (even again -> gone)

    QLineEdit *pathEdit;
    QAudioOutput *audioOut;   // The sound of the video is routed here — muted, so it never comes out loud
    QMediaPlayer *player;   // owns playback; renders into `video`
    QWidget *videoArea;   // everything below the path box; always on screen (fields hold placeholders)
    QVideoWidget *video;    // the preview: the video's frames, in videoArea — hidden while no video is valid
    QLabel *stats;          // size / resolution / length list beneath the player
    QWidget *resControls;   // the "Resolution [w] x [h] 100% 75% 50% 25%" row above the CRF field
    QSpinBox *widthSpin;   // 0 x 0 until a valid video loads (or a value is typed)
    QSpinBox *heightSpin;
    int srcW = 0, srcH = 0;    // source video's W x H (from metadata), aspect anchor for both fields
    bool resTouched = false;   // the user (or a %) changed the fields: stop auto-filling from metadata
    bool resSyncing = false;   // one field is being set programmatically: don't recompute back
    bool showDimensionError = false;   // the red line currently carries the even-dimension message
    bool encodeCanceled = false;   // this encode's exit is a user cancel, not an ffmpeg error
    QString ffmpegLog;         // stderr of the running encode, for showing its errors under Encode
    QWidget *crfControls;   // the "CRF [n]" row under the stats
    QSpinBox *crfEdit;   // CRF for "Encode": x264's range 0-51, steppable up/down
    QPushButton *encodeButton;   // start a re-encode of the loaded video at that CRF
    QWidget *progressRow;   // progress bar + square X (cancel), shown only while encoding
    QProgressBar *progressBar;
    QPushButton *cancelButton;   // kills the running encode
    QLabel *encodeError;   // red "File already exists" — same as image converter's save error
    QLabel *encodesLabel;   // one line per finished encode: "CRF n: size"
    QProcess *encoder;      // the running ffmpeg, null when idle
    QStringList encodedLines;   // lines for encodesLabel, cleared when a new video is loaded
    QFrame *dropBorder;    // blue frame drawn above everything while a drag hovers (hidden otherwise)
};
