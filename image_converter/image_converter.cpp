#include "image_converter.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

// Placeholder sub-page: centered content, and the sub-page convention —
// a button in the top-right corner that goes back to Home.
QWidget *createImageConverterPage(std::function<void()> goHome)
{
    auto page = new QWidget();

    QLabel *content = new QLabel("Image converter", page);
    content->setAlignment(Qt::AlignCenter);

    QPushButton *homeBtn = new QPushButton("Home", page);
    QObject::connect(homeBtn, &QPushButton::clicked, [goHome]() { goHome(); });

    QHBoxLayout *topRow = new QHBoxLayout();
    topRow->addWidget(homeBtn);
    topRow->addStretch();

    QVBoxLayout *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addLayout(topRow);      // top row: no stretch weight, so it hugs the top edge
    layout->addStretch();           // empty space with weight 1...
    layout->addWidget(content);     // ...the content (fixed height)...
    layout->addStretch();           // ...and more empty space. Top+bottom => centered.

    return page;
}
