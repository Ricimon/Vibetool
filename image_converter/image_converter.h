#pragma once

#include <QImage>
#include <QString>
#include <QWidget>

class QDragEnterEvent;
class QDragLeaveEvent;
class QDropEvent;
class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;
class QResizeEvent;

// The image converter sub-page. A path box sits in the middle of the page;
// drag a file from Explorer onto the page and the box gets its path. If the
// file is an image, a preview of it shows beneath the box.
class ImageConverterPage : public QWidget
{
    Q_OBJECT

public:
    explicit ImageConverterPage(QWidget *parent = nullptr);

    QString filePath() const;   // path currently in the box (empty until a file is dropped)

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;   // "a file can be dropped here"
    void dragLeaveEvent(QDragLeaveEvent *event) override;   // the drag left the page
    void dropEvent(QDropEvent *event) override;             // the file actually lands
    void resizeEvent(QResizeEvent *event) override;         // keep the border frame full-size

private:
    void updatePreview();          // load whatever image the box names (or clear, if none)
    void saveAsPng();             // save the loaded image next to its input file
    void saveAsJpg();             // save the preview image next to its input file

    QLineEdit *pathEdit;
    QLabel *preview;      // image preview, shown beneath the path box after a drop
    QFrame *dropBorder;   // blue frame drawn above everything while a drag hovers (hidden otherwise)

    QPushButton *saveButton;      // "Save as PNG", beneath the preview
    QPushButton *saveJpgButton;   // "Saved as JPG", to its right
    QLabel *saveError;            // red error line beneath the buttons (hidden unless there is one)
    QImage currentImage;      // what the box names, decoded at full size (null until a load succeeds)
};
