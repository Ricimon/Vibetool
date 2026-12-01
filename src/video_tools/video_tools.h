#pragma once

#include <QString>
#include <QWidget>

class QDragEnterEvent;
class QDragLeaveEvent;
class QDropEvent;
class QResizeEvent;

// "Video tools" sub-page. A path box sits in the middle of the page; drop a
// file on it (or type/paste a path) and, if it is an .mp4, the video plays
// below the box — muted, auto-playing, looping at the end. Only .mp4 is
// supported for now; anything else leaves the preview empty.
class QAudioOutput;
class QFrame;
class QLabel;
class QLineEdit;
class QMediaPlayer;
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

    QLineEdit *pathEdit;
    QAudioOutput *audioOut;   // the video's sound is routed here — muted, so it never comes out loud
    QMediaPlayer *player;   // owns playback; renders into `video`
    QVideoWidget *video;    // the preview: the video's frames, shown beneath the path box
    QLabel *stats;          // size / resolution / length / bitrate list beneath the player
    QFrame *dropBorder;    // blue frame drawn above everything while a drag hovers (hidden otherwise)
};
