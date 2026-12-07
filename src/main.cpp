// Qt "Vibetool" — one window, assembled by createMainWindow() in window.cpp:
// a home page with an "Image converter" button and a "Video tools" button; each
// opens its sub-page (folders image_converter/ and video_tools/), which has a
// button in the top-left corner that goes back to Home.
//
// This is the Qt equivalent of ../simple_windows_window: one window, no message
// loop, no WM_SIZE math — and here even the window assembly is one call.

#include <QApplication>   // the application object (event dispatch, app-wide settings)
#include <QFont>          // the app-wide font (Roboto)
#include <QFontDatabase>  // loads the bundled Roboto .ttf files into the font system
#include <QIcon>          // an icon in multiple sizes, loadable from resources

#include "window.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // App-wide font: Roboto, embedded by fonts.qrc - no Roboto install needed on
    // the machine running the app, and the look does not depend on its fonts.
    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/Roboto-Regular.ttf"));
    QFontDatabase::addApplicationFont(QStringLiteral(":/fonts/Roboto-Bold.ttf"));
    app.setFont(QFont("Roboto"));

    // Window icon (title bar + taskbar button), all platforms: the copy of
    // the icon embedded by icons.qrc. The Windows build additionally compiles
    // icon.ico into the exe itself (icon.rc) — that one is what Explorer and
    // file dialogs show.
    app.setWindowIcon(QIcon(":/icon.ico"));

    QWidget *window = createMainWindow();
    window->show();             // create the OS window and map it on screen
    return app.exec();        // start the event loop: block until the window closes
}
