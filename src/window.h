// The Vibetool window: top bar, Home page, and the tool sub-pages.
#ifndef WINDOW_H
#define WINDOW_H

#include <QWidget>

// Builds the whole window (unshown). Sub-pages are created when their Home
// button opens one and torn down on the way back to Home — a sub-page's UI
// elements don't exist while it isn't active, so the window only sizes to the
// page that is showing: on Home it stays at its default size (shrinkable),
// entering a tool expands it to fit, returning to Home restores the default.
QWidget *createMainWindow();

#endif   // WINDOW_H
