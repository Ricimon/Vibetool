#pragma once

#include <QString>
#include <QWidget>

class QDragEnterEvent;
class QDragLeaveEvent;
class QDropEvent;
class QFrame;
class QLineEdit;
class QResizeEvent;

// The image converter sub-page. A path box sits in the middle of the page;
// drag a file from Explorer onto the page and the box gets its path.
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
    QLineEdit *pathEdit;
    QFrame *dropBorder;   // blue frame drawn above everything while a drag hovers (hidden otherwise)
};
