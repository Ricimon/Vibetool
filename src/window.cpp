// The Vibetool window: a "Home" page with one button per tool, each opening its
// sub-page (image_converter/, video_tools/) under a Home/Pin top bar.
//
// Sub-pages are created when their button opens them and torn down on the way
// back to Home: their widgets don't exist while another page is showing, so
// they can't cost window size — the window only ever sizes to the page that
// is on screen.

#include "window.h"

#include <QHBoxLayout>   // a layout that places widgets in a horizontal row
#include <QLabel>         // a widget that displays text
#include <QPushButton>    // a clickable button widget
#include <QSize>          // width/height pairs (the square pin button)
#include <QStackedWidget> // shows exactly one of its child "pages" at a time
#include <QVBoxLayout>    // a layout: places widgets in a vertical column and re-lays them out on resize


#include "qt_utils.h"
#include "google_translate/google_translate.h"
#include "image_converter/image_converter.h"
#include "number_tools/number_tools.h"
#include "video_tools/video_tools.h"

QWidget *createMainWindow()
{
    QWidget *window = new QWidget();
    window->setWindowTitle("Vibetool");   // text in the title bar
    window->resize(400, 300);              // starting size; user can resize freely
    const QSize homeDefaultSize = window->size();

    // The window has two rows: a back-button row, and the pages beneath it. A page
    // never renders in the back-button's row. Home is added first; every sub-page's
    // row gets the "Home" button that goes back to it. The row itself stays on
    // every page (it sets the row height, pushing the page content down); on Home
    // only its "Home" button is hidden. The "Pin" button toggles always-on-top.
    QWidget *topBar = new QWidget(window);
    QHBoxLayout *topBarLayout = new QHBoxLayout(topBar);
    topBarLayout->setContentsMargins(0, 0, 0, 0);
    QPushButton *backBtn = new QPushButton("Home", topBar);
    backBtn->setObjectName("backButton");
    topBarLayout->addWidget(backBtn);
    topBarLayout->addStretch();   // the stretch pushes Home to the left edge and Pin to the right one
    // Pin: a pushpin emoji as its label (the platform renders it; on Windows
    // that's Segoe UI Emoji, on Linux an emoji font such as Noto Color Emoji).
    SquareButton *pinBtn = new SquareButton("📌", topBar);
    pinBtn->setCheckable(true);
    installWindowPin(pinBtn, window);
    topBarLayout->addWidget(pinBtn);

    QStackedWidget *pages = new QStackedWidget(window);
    QVBoxLayout *winLayout = new QVBoxLayout(window);
    winLayout->setContentsMargins(0, 0, 0, 0);
    winLayout->addWidget(topBar);   // back-button row (hidden while Home is shown)
    winLayout->addWidget(pages);

    // Draggable contents: Qt routes a mouse press to the deepest visible child,
    // so an empty area lands on the widget that covers it (labels are made
    // transparent to the mouse so they don't stop it there). A press landing on
    // the back-button bar, a page, or the window itself therefore starts a drag;
    // interactive children (buttons, path box) get their own presses first and
    // can never start one.
    auto *windowDrag = new WindowDrag(window);   // parented: cleaned up with the window
    topBar->installEventFilter(windowDrag);
    window->installEventFilter(windowDrag);

    // ----------------------------- home -----------------------------
    QWidget *home = new QWidget();

    auto buttonSize = QSize(90, 90);

    QPushButton *converterBtn = createQPushButtonWithWordWrap(home, "Image converter");
    converterBtn->setObjectName("converterButton");
    converterBtn->setFixedSize(buttonSize);   // square: same width and height, and fixed on resize
    QPushButton *videoBtn = createQPushButtonWithWordWrap(home, "Video tools");
    videoBtn->setObjectName("videoToolsButton");
    videoBtn->setFixedSize(buttonSize);
    QPushButton *translateBtn = createQPushButtonWithWordWrap(home, "Google Translate");
    translateBtn->setObjectName("googleTranslateButton");
    translateBtn->setFixedSize(buttonSize);
    QPushButton *numberBtn = createQPushButtonWithWordWrap(home, "Number tools");
    numberBtn->setObjectName("numberToolsButton");
    numberBtn->setFixedSize(buttonSize);

    QHBoxLayout *topRow = new QHBoxLayout();
    topRow->addWidget(converterBtn);
    topRow->addWidget(videoBtn);
    topRow->addWidget(translateBtn);
    topRow->addWidget(numberBtn);
    topRow->addStretch();          // stretch after the buttons pushes them to the left edge (top-left corner)

    QVBoxLayout *homeLayout = new QVBoxLayout(home);
    homeLayout->addLayout(topRow);      // top row: no stretch weight, so it hugs the top edge
    homeLayout->addStretch();           // empty space with weight 1...
    home->installEventFilter(windowDrag);

    pages->addWidget(home);

    // ----------------------------- sub-pages -----------------------------
    // A sub-page's widgets only exist while its page is showing: it is created
    // when the button opens it and destroyed on the way back to Home, so nothing
    // below the top bar costs size while Home (or another tool) is up. The stack
    // itself is the bookkeeping: while Home is shown, no sub-page is in it.
    auto enterSubPage = [window, pages](QWidget *page) {
        pages->addWidget(page);
        pages->setCurrentWidget(page);
        // Grow (never shrink) to fit the page that just appeared.
        const QSize hint = window->sizeHint();
        window->resize(qMax(window->width(), hint.width()), qMax(window->height(), hint.height()));
    };

    // The sub-page lives in the image_converter/ folder, built per visit.
    QObject::connect(converterBtn, &QPushButton::clicked, [enterSubPage, windowDrag]() {
        ImageConverterPage *page = new ImageConverterPage();
        page->installEventFilter(windowDrag);
        enterSubPage(page);
    });

    // The sub-page lives in the video_tools/ folder, built per visit.
    QObject::connect(videoBtn, &QPushButton::clicked, [enterSubPage, windowDrag]() {
        VideoToolsPage *page = new VideoToolsPage();
        page->installEventFilter(windowDrag);
        enterSubPage(page);
    });

    // The sub-page lives in the google_translate/ folder, built per visit.
    QObject::connect(translateBtn, &QPushButton::clicked, [enterSubPage, windowDrag]() {
        GoogleTranslatePage *page = new GoogleTranslatePage();
        page->installEventFilter(windowDrag);
        enterSubPage(page);
    });
    // The sub-page lives in the number_tools/ folder, built per visit.
    QObject::connect(numberBtn, &QPushButton::clicked, [enterSubPage, windowDrag]() {
        NumberToolsPage *page = new NumberToolsPage();
        page->installEventFilter(windowDrag);
        enterSubPage(page);
    });

    // Back to Home: the current sub-page is removed from the stack and destroyed
    // (its widgets stop existing), and the window goes back to its default size.
    QObject::connect(backBtn, &QPushButton::clicked, [window, pages, home, winLayout, homeDefaultSize]() {
        QWidget *current = pages->currentWidget();
        if (current == nullptr || current == home)   // Home is already shown: nothing to do
            return;
        pages->setCurrentWidget(home);
        pages->removeWidget(current);
        delete current;   // the page's widgets stop existing right here
        // Every layout activation resets a window's minimum size to the layout's, and this one is
        // still carrying the deleted sub-page's — dirty it and re-activate on the spot so the
        // default-size resize below isn't clamped by it.
        // The stack's cached size constraint still describes the deleted sub-page, and every layout
        // activation resets a window's minimum size to its layout's — drop that cache and re-
        // activate on the spot so the default-size resize below isn't clamped by it.
        pages->updateGeometry();
        winLayout->activate();
        window->resize(homeDefaultSize);   // back to the Home default size
    });

    // The back-button row exists exactly while a sub-page is shown: showing/hiding
    // backBtn both draws the button and gives/takes its row (the layout reflows).
    backBtn->hide();   // Home is the initial page: the row stays, its button is hidden
    QObject::connect(pages, &QStackedWidget::currentChanged, [pages, home, backBtn](int) {
        backBtn->setVisible(pages->currentWidget() != home);
    });

    return window;
}
