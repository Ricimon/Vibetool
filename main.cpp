// Qt "Hello, World!" — a resizable window with centered text.
//
// This is the Qt equivalent of ../simple_windows_window: one file, one window.
// Compare with that project and you can see exactly what Qt does for you:
// no window class registration, no message loop, no WM_SIZE math.

#include <QApplication>   // the application object (event dispatch, app-wide settings)
#include <QLabel>         // a widget that displays text
#include <QVBoxLayout>    // a layout: places widgets in a vertical row and re-lays them out on resize
#include <QWidget>        // the basic window/widget type

int main(int argc, char *argv[])
{
    // Must exist before any other Qt object. Like [Win32] it owns the
    // message/event pump for the whole process.
    QApplication app(argc, argv);

    // A top-level QWidget (no parent) *is* a window on screen.
    // It is resizable by default — there is no flag to enable that,
    // unlike WS_THICKFRAME in Win32: thick frames are just how windows work here.
    QWidget window;
    window.setWindowTitle("Hello, World!");  // text in the title bar
    window.resize(400, 300);                 // starting size; user can resize freely

    // The text itself is a widget, placed inside the window.
    // Child widgets are created with a parent pointer: the parent owns them
    // (deleted when it goes away) and knows to place them in its layout.
    QLabel *label = new QLabel("Hello, World!", &window);
    label->setAlignment(Qt::AlignCenter);     // center the text inside the label

    // The layout is what makes resizing "work" without any code:
    // stretch items above and below absorb all extra height, so the label
    // stays centered at every window size. When you drag an edge, Qt
    // relays out the whole hierarchy automatically (no WM_SIZE handler needed).
    QVBoxLayout *layout = new QVBoxLayout(&window);
    layout->addStretch();       // empty space with weight 1...
    layout->addWidget(label);   // ...the label (fixed height)...
    layout->addStretch();       // ...and more empty space. Top+bottom => centered.

    window.show();             // create the OS window and map it on screen
    return app.exec();        // start the event loop: block until a window closes
}
