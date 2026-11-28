// Qt "Vibetool" — a home page with an "Image converter" button. The button
// opens the image converter sub-page (folder image_converter/), which has a
// button in the top-left corner that goes back to Home.
//
// This is the Qt equivalent of ../simple_windows_window: one file, one window.
// Compare with that project and you can see exactly what Qt does for you:
// no window class registration, no message loop, no WM_SIZE math.

#include <QApplication>   // the application object (event dispatch, app-wide settings)
#include <QDebug>         // qDebug() — Qt's logging facility, writes to the console
#include <QHBoxLayout>    // a layout that places widgets in a horizontal row
#include <QLabel>         // a widget that displays text
#include <QPushButton>    // a clickable button widget
#include <QStackedWidget> // shows exactly one of its child "pages" at a time
#include <QVBoxLayout>    // a layout: places widgets in a vertical column and re-lays them out on resize
#include <QWidget>        // the basic window/widget type

#include "qt_utils.h"
#include "image_converter/image_converter.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QWidget window;
    window.setWindowTitle("Vibetool");  // text in the title bar
    window.resize(400, 300);            // starting size; user can resize freely

    // The window shows one page at a time. Home is added first, and every
    // sub-page's top-left button goes back to it.
    QStackedWidget *pages = new QStackedWidget(&window);
    QVBoxLayout *winLayout = new QVBoxLayout(&window);
    winLayout->addWidget(pages);

    // ----------------------------- home -----------------------------
    QWidget *home = new QWidget();

    QLabel *label = new QLabel("Hello, World!", home);
    label->setAlignment(Qt::AlignCenter);     // center the text inside the label

    QPushButton *converterBtn = createQPushButtonWithWordWrap(home, "Image converter");
    converterBtn->setFixedSize(QSize(90, 90));   // square: same width and height, and fixed on resize

    QHBoxLayout *topRow = new QHBoxLayout();
    topRow->addWidget(converterBtn);
    topRow->addStretch();          // stretch after the button pushes it to the left edge (top-left corner)

    QVBoxLayout *homeLayout = new QVBoxLayout(home);
    homeLayout->addLayout(topRow);      // top row: no stretch weight, so it hugs the top edge
    homeLayout->addStretch();           // empty space with weight 1...
    homeLayout->addWidget(label);       // ...the label (fixed height)...
    homeLayout->addStretch();           // ...and more empty space. Top+bottom => centered.

    pages->addWidget(home);

    // The sub-page lives in the image_converter/ folder. Its constructor takes one
    // callback: what "go back to Home" must do.
    ImageConverterPage *converterPage = new ImageConverterPage(
        [pages, home]() { pages->setCurrentWidget(home); });

    QObject::connect(converterBtn, &QPushButton::clicked, [pages, converterPage]() {
        pages->setCurrentWidget(converterPage);
    });

    pages->addWidget(converterPage);

    window.show();             // create the OS window and map it on screen
    return app.exec();        // start the event loop: block until a window closes
}
