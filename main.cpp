// Qt "Vibetool" — a home page with an "Image converter" button. The button
// opens the image converter sub-page (folder image_converter/), which has a
// button in the top-left corner that goes back to Home.
//
// This is the Qt equivalent of ../simple_windows_window: one file, one window.
// Compare with that project and you can see exactly what Qt does for you:
// no window class registration, no message loop, no WM_SIZE math.

#include <QApplication>   // the application object (event dispatch, app-wide settings)
#include <QDebug>         // qDebug() — Qt's logging facility, writes to the console
#include <QIcon>          // an icon in multiple sizes, loadable from resources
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

    // Window icon (title bar + taskbar button), all platforms: the copy of
    // the icon embedded by icons.qrc. The Windows build additionally compiles
    // icon.ico into the exe itself (icon.rc) — that one is what Explorer and
    // file dialogs show.
    app.setWindowIcon(QIcon(":/icon.ico"));

    QWidget window;
    window.setWindowTitle("Vibetool");  // text in the title bar
    window.resize(400, 300);            // starting size; user can resize freely

    // The window has two rows: a back-button row, and the pages beneath it. A page
    // never renders in the back-button's row. Home is added first; every sub-page's
    // row gets the "Home" button that goes back to it.
    QWidget *topBar = new QWidget(&window);
    QHBoxLayout *topBarLayout = new QHBoxLayout(topBar);
    topBarLayout->setContentsMargins(0, 0, 0, 0);
    QPushButton *backBtn = new QPushButton("Home", topBar);
    topBarLayout->addWidget(backBtn);
    topBarLayout->addStretch();   // the stretch pushes the button to the left edge

    QStackedWidget *pages = new QStackedWidget(&window);
    QVBoxLayout *winLayout = new QVBoxLayout(&window);
    winLayout->setContentsMargins(0, 0, 0, 0);
    winLayout->addWidget(topBar);   // back-button row (hidden while Home is shown)
    winLayout->addWidget(pages);

    // ----------------------------- home -----------------------------
    QWidget *home = new QWidget();

    QPushButton *converterBtn = createQPushButtonWithWordWrap(home, "Image converter");
    converterBtn->setFixedSize(QSize(90, 90));   // square: same width and height, and fixed on resize

    QHBoxLayout *topRow = new QHBoxLayout();
    topRow->addWidget(converterBtn);
    topRow->addStretch();          // stretch after the button pushes it to the left edge (top-left corner)

    QVBoxLayout *homeLayout = new QVBoxLayout(home);
    homeLayout->addLayout(topRow);      // top row: no stretch weight, so it hugs the top edge
    homeLayout->addStretch();           // empty space with weight 1...

    pages->addWidget(home);

    // The sub-page lives in the image_converter/ folder.
    ImageConverterPage *converterPage = new ImageConverterPage();

    QObject::connect(converterBtn, &QPushButton::clicked, [pages, converterPage]() {
        pages->setCurrentWidget(converterPage);
    });

    QObject::connect(backBtn, &QPushButton::clicked, [pages, home]() {
        pages->setCurrentWidget(home);
    });

    // The back-button row exists exactly while a sub-page is shown: showing/hiding
    // topBar both draws the button and gives/takes its row (the layout reflows).
    topBar->hide();   // Home is the initial page: no back-button row
    QObject::connect(pages, &QStackedWidget::currentChanged, [pages, home, topBar](int) {
        topBar->setVisible(pages->currentWidget() != home);
    });

    pages->addWidget(converterPage);

    // Draggable contents: Qt routes a mouse press to the deepest visible child,
    // so an empty area lands on the widget that covers it (labels are made
    // transparent to the mouse so they don't stop it there). A press landing on
    // the back-button bar, a page, or the window itself therefore starts a drag;
    // interactive children (buttons, path box) get their own presses first and
    // can never start one.
    for (QLabel *label : window.findChildren<QLabel *>())
        label->setAttribute(Qt::WA_TransparentForMouseEvents);

    auto *windowDrag = new WindowDrag(&window);   // parented: cleaned up with the window
    topBar->installEventFilter(windowDrag);
    home->installEventFilter(windowDrag);
    converterPage->installEventFilter(windowDrag);
    window.installEventFilter(windowDrag);

    window.show();             // create the OS window and map it on screen
    return app.exec();        // start the event loop: block until a window closes
}
