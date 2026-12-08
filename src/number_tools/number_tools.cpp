#include "number_tools.h"

#include <QGridLayout>    // one grid: both rows' input and output columns line up
#include <QLabel>         // a widget that displays text
#include <QLineEdit>      // a box for typing
#include <QVBoxLayout>    // a layout: places widgets in a vertical column and re-lays them out on resize

NumberToolsPage::NumberToolsPage(QWidget *parent)
    : QWidget(parent), hexInput(nullptr), decOutput(nullptr), decInput(nullptr), hexOutput(nullptr)
{
    QLabel *content = new QLabel("Number tools", this);
    content->setAlignment(Qt::AlignCenter);

    // Row one: a hexadecimal number in, its decimal value out. The 0x sits in
    // front of the field as its label; the field itself carries only digits.
    QLabel *hexPrefix = new QLabel("0x", this);
    hexPrefix->setContentsMargins(0, 0, 6, 0);   // a little air between the label and the field
    hexInput = new QLineEdit(this);
    hexInput->setObjectName("hexInput");
    decOutput = new QLineEdit(this);
    decOutput->setObjectName("decOutput");
    decOutput->setReadOnly(true);   // output only: the user copies it, never types in it
    decOutput->setAlignment(Qt::AlignRight);

    // The two rows share one grid so the columns line up: the prefix, then the
    // input column, then the output column. Row two leaves the prefix cell
    // empty, which is what puts its field directly under row one's.
    QGridLayout *rows = new QGridLayout();
    rows->addWidget(hexPrefix, 0, 0);   // the prefix: only in front of the hex field
    rows->addWidget(hexInput,  0, 1);
    rows->addWidget(decOutput, 0, 2);

    // Row two: a decimal number in, its hexadecimal value out (0x-prefixed).
    decInput = new QLineEdit(this);
    decInput->setObjectName("decInput");
    hexOutput = new QLineEdit(this);
    hexOutput->setObjectName("hexOutput");
    hexOutput->setReadOnly(true);   // output only: the user copies it, never types in it
    hexOutput->setAlignment(Qt::AlignRight);

    rows->addWidget(decInput,  1, 1);
    rows->addWidget(hexOutput, 1, 2);
    rows->setHorizontalSpacing(0);   // no gap: the inputs' right edge is the outputs' left edge
    rows->setColumnStretch(2, 1);   // extra window width goes to the output column

    QVBoxLayout *center = new QVBoxLayout();
    center->addWidget(content);
    center->addLayout(rows);

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addLayout(center);      // ...the title + two rows (fixed height)...
    layout->addStretch();           // ...and more empty space. Top+bottom => centered.

    hexInput->setMinimumWidth(180);
    decInput->setMinimumWidth(180);
    decOutput->setMinimumWidth(180);
    hexOutput->setMinimumWidth(180);

    // Live conversion: each field keeps its output in sync as it changes.
    QObject::connect(hexInput, &QLineEdit::textChanged, this, [this]() { updateDecOutput(); });
    QObject::connect(decInput, &QLineEdit::textChanged, this, [this]() { updateHexOutput(); });
}

void NumberToolsPage::updateDecOutput()
{
    const QString t = hexInput->text();
    // Only digits (a-f in either case); the 0x is the prefix label, not typed text.
    bool ok = !t.isEmpty();
    for (const QChar &ch : t) {
        if (!(ch >= QLatin1Char('0') && ch <= QLatin1Char('9')) && !(ch >= QLatin1Char('a') && ch <= QLatin1Char('f'))
            && !(ch >= QLatin1Char('A') && ch <= QLatin1Char('F')))
            ok = false;
    }
    const quint64 v = ok ? t.toULongLong(&ok, 16) : 0;   // also false past 2^64-1
    decOutput->setText(ok ? QString::number(v) : QString());
}

void NumberToolsPage::updateHexOutput()
{
    const QString t = decInput->text();
    bool ok = !t.isEmpty();
    for (const QChar &ch : t) {
        if (!(ch >= QLatin1Char('0') && ch <= QLatin1Char('9')))
            ok = false;
    }
    const quint64 v = ok ? t.toULongLong(&ok, 10) : 0;   // also false past 2^64-1
    hexOutput->setText(ok ? QStringLiteral("0x") + QString::number(v, 16) : QString());
}
