#include "qt_utils.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QWidget>

// Source - https://stackoverflow.com/a/52053310
// Posted by user10283628
// Retrieved 2026-11-27, License - CC BY-SA 4.0
QPushButton *createQPushButtonWithWordWrap(QWidget *parent, const QString &text)
{
    auto btn = new QPushButton(parent);
    auto label = new QLabel(text, btn);
    label->setWordWrap(true);
    label->setAlignment(Qt::AlignCenter);

    auto layout = new QHBoxLayout(btn);
    layout->addWidget(label, 0, Qt::AlignCenter);

    return btn;
}

QSize SquareButton::sizeHint() const
{
    const QSize hint = QPushButton::sizeHint();
    return QSize(hint.height(), hint.height());
}

void installWindowPin(QPushButton *pin, QWidget *window)
{
    QObject::connect(pin, &QPushButton::toggled, [window](bool pinned)
                     {
                         window->setWindowFlag(Qt::WindowStaysOnTopHint, pinned);
                         window->show(); // a flag change only takes effect on the next show
                     });
}

WindowDrag::WindowDrag(QObject *parent) : QObject(parent) {}

bool WindowDrag::eventFilter(QObject *watched, QEvent *event)
{
    const QWidget *host = qobject_cast<const QWidget *>(watched);
    switch (event->type())
    {
    case QEvent::MouseButtonPress:
    {
        const auto *mouse = static_cast<const QMouseEvent *>(event);
        if (mouse->button() == Qt::LeftButton)
        {
            dragging = true;
            grabOffset = mouse->globalPosition().toPoint() - host->window()->pos();
        }
        break;
    }
    case QEvent::MouseMove:
    {
        const auto *mouse = static_cast<const QMouseEvent *>(event);
        if (dragging && (mouse->buttons() & Qt::LeftButton))
            host->window()->move(mouse->globalPosition().toPoint() - grabOffset); // keep the grab point under the cursor
        break;
    }
    case QEvent::MouseButtonRelease:
    {
        const auto *mouse = static_cast<const QMouseEvent *>(event);
        if (mouse->button() == Qt::LeftButton)
            dragging = false;
        break;
    }
    default:
        break;
    }
    return false; // never consume the event
}
