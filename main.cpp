// Qt "Hello, World!" — a resizable window with centered text and a button
// in the top-left corner. The button logs to the console when clicked.
//
// This is the Qt equivalent of ../simple_windows_window: one file, one window.
// Compare with that project and you can see exactly what Qt does for you:
// no window class registration, no message loop, no WM_SIZE math.

#include <QApplication>   // the application object (event dispatch, app-wide settings)
#include <QDebug>         // qDebug() — Qt's logging facility, writes to the console
#include <QHBoxLayout>    // a layout that places widgets in a horizontal row
#include <QLabel>         // a widget that displays text
#include <QPushButton>    // a clickable button widget
#include <QVBoxLayout>    // a layout: places widgets in a vertical column and re-lays them out on resize
#include <QWidget>        // the basic window/widget type
#include "qt_utils.h"

int main(int argc, char *argv[])
{
    // Must exist before any other Qt object. Like [Win32] it owns the
    // message/event pump for the whole process.
    QApplication app(argc, argv);

    // A top-level QWidget (no parent) *is* a window on screen.
    // It is resizable by default — there is no flag to enable that,
    // unlike WS_THICKFRAME in Win32: thick frames are just how windows work here.
    QWidget window;
    window.setWindowTitle("Vibetool");  // text in the title bar
    window.resize(400, 300);                 // starting size; user can resize freely

    // The text itself is a widget, placed inside the window.
    // Child widgets are created with a parent pointer: the parent owns them
    // (deleted when it goes away) and knows to place them in its layout.
    QLabel *label = new QLabel("Hello, World!", &window);
    label->setAlignment(Qt::AlignCenter);     // center the text inside the label

    // The button lives in a row of its own at the top; the stretch after it
    // is what pushes the button against the left edge (top-left corner).
    QPushButton *button = createQPushButtonWithWordWrap(&window, "Image converter");
    button->setFixedSize(QSize(90, 90));   // square: same width and height, and fixed on resize
    QHBoxLayout *topRow = new QHBoxLayout();
    topRow->addWidget(button);
    topRow->addStretch();

    // The layout is what makes resizing "work" without any code:
    // stretch items above and below absorb all extra height, so the label
    // stays centered at every window size. When you drag an edge, Qt
    // relays out the whole hierarchy automatically (no WM_SIZE handler needed).
    QVBoxLayout *layout = new QVBoxLayout(&window);
    layout->addLayout(topRow);      // top row: no stretch weight, so it hugs the top edge
    layout->addStretch();           // empty space with weight 1...
    layout->addWidget(label);       // ...the label (fixed height)...
    layout->addStretch();           // ...and more empty space. Top+bottom => centered.

    // Qt's replacement for a callback: connect a *signal* (the button announces
    // "clicked") to any function. This lambda runs on every click. The whole
    // input->logic chain of the Win32 project (queue, GetMessage, dispatch)
    // is this one line.
    QObject::connect(button, &QPushButton::clicked, []() {
        qDebug() << "Button clicked!";
    });

    window.show();             // create the OS window and map it on screen
    return app.exec();        // start the event loop: block until a window closes
}