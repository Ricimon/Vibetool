#pragma once

#include <QObject>
#include <QPoint>

class QEvent;
class QString;
class QPushButton;
class QWidget;

QPushButton *createQPushButtonWithWordWrap(QWidget *parent, const QString &text);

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
    QPoint grabOffset;   // cursor offset from the window's top-left corner when the drag started
};
