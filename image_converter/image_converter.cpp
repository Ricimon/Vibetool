#include "image_converter.h"

#include <QDragEnterEvent>
#include <QDropEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

// Placeholder sub-page: centered content, and the sub-page convention —
// a button in the top-left corner that goes back to Home.
ImageConverterPage::ImageConverterPage(std::function<void()> goHome, QWidget *parent)
    : QWidget(parent), pathEdit(nullptr)
{
    setAcceptDrops(true);   // register this widget as a drop target (otherwise no drags are ever offered to it)
    QLabel *content = new QLabel("Image converter", this);
    content->setAlignment(Qt::AlignCenter);

    // The file path box. Dragging a file onto the page fills it (see the
    // drop events below); being a line edit, you can also type/paste a path.
    pathEdit = new QLineEdit(this);
    pathEdit->setPlaceholderText("Drag a file here");

    QPushButton *homeBtn = new QPushButton("Home", this);
    QObject::connect(homeBtn, &QPushButton::clicked, [goHome]() { goHome(); });

    QHBoxLayout *topRow = new QHBoxLayout();
    topRow->addWidget(homeBtn);
    topRow->addStretch();

    QVBoxLayout *center = new QVBoxLayout();
    center->addWidget(content);
    center->addWidget(pathEdit);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addLayout(topRow);      // top row: no stretch weight, so it hugs the top edge
    layout->addStretch();           // empty space with weight 1...
    layout->addLayout(center);      // ...the title + path box (fixed height)...
    layout->addStretch();           // ...and more empty space. Top+bottom => centered.
}

QString ImageConverterPage::filePath() const
{
    return pathEdit->text();
}

// A drag hovers over the page: accept it if it carries file URLs.
void ImageConverterPage::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls())
        event->acceptProposedAction();
}

// The drag ended on the page: take the first file's path into the box.
void ImageConverterPage::dropEvent(QDropEvent *event)
{
    const QList<QUrl> urls = event->mimeData()->urls();
    if (urls.isEmpty())
        return;
    const QString path = urls.first().toLocalFile();
    if (!path.isEmpty())
        pathEdit->setText(path);
}
