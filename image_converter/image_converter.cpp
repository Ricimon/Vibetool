#include "image_converter.h"
#include "image_decode.h"

#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDropEvent>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QPushButton>
#include <QPixmap>
#include <QResizeEvent>
#include <QVBoxLayout>
#include <QWidget>

const int previewWidth = 380;
const int previewHeight = 200;

// Placeholder sub-page: just the centered title + path box. Navigation
// (the "Home" button) is owned by main.cpp, which renders it above the pages.
ImageConverterPage::ImageConverterPage(QWidget *parent)
    : QWidget(parent), pathEdit(nullptr), preview(nullptr), dropBorder(nullptr),
      saveButton(nullptr), saveError(nullptr)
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
    preview->setFixedSize(QSize(previewWidth, previewHeight));

    // Keep the preview in sync with the box no matter what changes it: typing,
    // pasting, or a drop (a drop just sets the text, which fires this too).
    QObject::connect(pathEdit, &QLineEdit::textChanged, this, [this]() { updatePreview(); });

    // Save as PNG, beneath the preview: writes <same name>.png next to the input
    // file. The error line sits under the button and shows only on a conflict.
    saveButton = new QPushButton("Save as PNG", this);
    QObject::connect(saveButton, &QPushButton::clicked, this, [this]() { saveAsPng(); });
    saveButton->setEnabled(false);   // grayed out until an image is loaded
    saveError = new QLabel(this);
    saveError->setStyleSheet("color: red;");
    saveError->hide();

    QVBoxLayout *center = new QVBoxLayout();
    center->addWidget(content);
    center->addWidget(pathEdit);
    center->addWidget(preview);    // beneath the path box, per layout order
    center->addWidget(saveButton); // beneath the preview
    center->addWidget(saveError);  // beneath the button (hidden unless it has text)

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
void ImageConverterPage::updatePreview()
{
    const QString path = pathEdit->text();
    QPixmap image(path);   // Qt opens what its installation can (PNG, JPG, ...)
    if (image.isNull()) {
        QImage foreign = decodeForeignImage(path);   // WebP / AVIF: decoded here instead
        if (!foreign.isNull())
            image = QPixmap::fromImage(foreign);
    }
    if (image.isNull()) {
        preview->clear();
        currentImage = QImage();
    }
    else {
        currentImage = image.toImage();   // full-size original, for "Save as PNG"
        preview->setPixmap(image.scaled(QSize(previewWidth, previewHeight), Qt::KeepAspectRatio));
    }
    saveButton->setEnabled(!currentImage.isNull());   // only clickable while an image is loaded
    saveError->hide();   // a freshly named file can't be an overwrite yet
}

// Save the loaded image at its own size as <same name>.png in the input file's
// directory; if that .png already exists, say so under the button (no overwrite).
void ImageConverterPage::saveAsPng()
{
    if (currentImage.isNull())
        return;   // nothing loaded: nothing to save

    const QFileInfo info(pathEdit->text());
    const QString target = QDir(info.absolutePath()).filePath(info.completeBaseName() + ".png");
    if (QFileInfo::exists(target)) {
        saveError->setText("File already exists");
        saveError->show();
        return;
    }

    currentImage.save(target, "PNG");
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
