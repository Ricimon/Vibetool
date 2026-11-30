#pragma once

#include <QObject>
#include <QPoint>
#include <QPushButton>
#include <QSize>

class QEvent;
class QString;
class QWidget;

QPushButton *createQPushButtonWithWordWrap(QWidget *parent, const QString &text);

// A push button that is as wide as it is tall: the height stays what the
// text would normally make it; only the width follows that height instead of
// the label's own advance width (which an emoji font makes very wide).
class SquareButton : public QPushButton
{
public:
    using QPushButton::QPushButton;
    QSize sizeHint() const override;
};

// Connects a checkable pin button so that its checked state is always equal to
// whether the window carries Qt::WindowStaysOnTopHint (stays above every other
// window). The flag only takes effect on the next show(), hence the re-show.
void installWindowPin(QPushButton *pin, QWidget *window);

// Makes a top-level window movable by dragging its contents. Qt routes a mouse
// press to the deepest visible child widget, so a press on an empty area (or on
// a child made Qt::WA_TransparentForMouseEvents) lands on the widget that
// covers the area — install this filter on such widgets (and on the window
// itself) and a left-drag there moves their top-level window. Interactive
// children (buttons, text boxes) get their own presses first and can never
// start a drag. One instance may serve several hosts: only one drag is ever
// active at a time.
class WindowDrag : public QObject
{
public:
    explicit WindowDrag(QObject *parent = nullptr);
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    bool dragging = false;
    QPoint grabOffset; // cursor offset from the window's top-left corner when the drag started
};
