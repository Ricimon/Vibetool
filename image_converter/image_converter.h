#pragma once

#include <QString>
#include <functional>
#include <QWidget>

class QDragEnterEvent;
class QDropEvent;
class QLineEdit;

// The image converter sub-page. A path box sits in the middle of the page;
// drag a file from Explorer onto the page and the box gets its path.
class ImageConverterPage : public QWidget
{
    Q_OBJECT

public:
    explicit ImageConverterPage(std::function<void()> goHome, QWidget *parent = nullptr);

    QString filePath() const;   // path currently in the box (empty until a file is dropped)

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;   // "a file can be dropped here"
    void dropEvent(QDropEvent *event) override;             // the file actually lands

private:
    QLineEdit *pathEdit;
};
