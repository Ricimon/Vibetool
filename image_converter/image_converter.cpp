#include "image_converter.h"
#include "image_decode.h"

#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDropEvent>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QPixmap>
#include <QResizeEvent>
#include <QVBoxLayout>
#include <QWidget>

// Placeholder sub-page: just the centered title + path box. Navigation
// (the "Home" button) is owned by main.cpp, which renders it above the pages.
ImageConverterPage::ImageConverterPage(QWidget *parent)
    : QWidget(parent), pathEdit(nullptr), preview(nullptr), dropBorder(nullptr)
{
    setAcceptDrops(true);   // register this widget as a drop target (otherwise no drags are ever offered to it)
    QLabel *content = new QLabel("Image converter", this);
    content->setAlignment(Qt::AlignCenter);

    // The file path box. Dragging a file onto the page fills it (see the
    // drop events below); being a line edit, you can also type/paste a path.
    pathEdit = new QLineEdit(this);
    pathEdit->setPlaceholderText("Drag a file here");

    // Preview of the dropped image; empty until a drop succeeds in loading one.
    preview = new QLabel(this);
    preview->setAlignment(Qt::AlignCenter);

    // Keep the preview in sync with the box no matter what changes it: typing,
    // pasting, or a drop (a drop just sets the text, which fires this too).
    QObject::connect(pathEdit, &QLineEdit::textChanged, this, [this]() { updatePreview(); });

    QVBoxLayout *center = new QVBoxLayout();
    center->addWidget(content);
    center->addWidget(pathEdit);
    center->addWidget(preview);   // beneath the path box, per layout order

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

void ImageConverterPage::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    dropBorder->setGeometry(rect());   // the border frame always covers the whole page
}

QString ImageConverterPage::filePath() const
{
    return pathEdit->text();
}

// Load whatever image the path box currently names into the preview label;
// clear the preview if there is no file, or it does not decode as an image.
void ImageConverterPage::updatePreview() const
{
    const QString path = pathEdit->text();
    QPixmap image(path);   // Qt opens what its installation can (PNG, JPG, ...)
    if (image.isNull()) {
        QImage foreign = decodeForeignImage(path);   // WebP / AVIF: decoded here instead
        if (!foreign.isNull())
            image = QPixmap::fromImage(foreign);
    }
    if (image.isNull())
        preview->clear();
    else
        preview->setPixmap(image.scaled(QSize(380, 200), Qt::KeepAspectRatio));
}

// A drag hovers over the page: accept it if it carries file URLs,
// and show the blue border for as long as the hover lasts.
void ImageConverterPage::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
        dropBorder->show();
        dropBorder->raise();   // paint above every other child, so nothing covers the border
    }
}

void ImageConverterPage::dragLeaveEvent(QDragLeaveEvent *)
{
    dropBorder->hide();
}

// The drag ended on the page: take the first file's path into the box. Setting
// the text is enough — textChanged keeps the preview in sync (updatePreview).
void ImageConverterPage::dropEvent(QDropEvent *event)
{
    const QList<QUrl> urls = event->mimeData()->urls();
    if (!urls.isEmpty()) {
        const QString path = urls.first().toLocalFile();
        if (!path.isEmpty())
            pathEdit->setText(path);
    }
    dropBorder->hide();   // the drop ended the hover: clear the border
}
