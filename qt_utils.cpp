#include "qt_utils.h"

#include <QHBoxLayout>
#include <QLabel>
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
