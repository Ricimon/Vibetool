#include "number_tools.h"

#include <QGridLayout>    // one grid: both rows' input and output columns line up
#include <QLabel>         // a widget that displays text
#include <QLineEdit>      // a box for typing
#include <QVBoxLayout>    // a layout: places widgets in a vertical column and re-lays them out on resize

NumberToolsPage::NumberToolsPage(QWidget *parent)
    : QWidget(parent)   // the members carry their nullptr defaults in the header
{
    QLabel *content = new QLabel("Number tools", this);
    content->setAlignment(Qt::AlignCenter);

    // Row one: a hexadecimal number in, its decimal value out. Each row is
    // prefixed with its input type (Hex / Decimal) and carries an arrow
    // between its field and its output.
    QLabel *hexLabel = new QLabel("Hex", this);
    hexLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    hexLabel->setContentsMargins(0, 0, 6, 0);   // a little air between the label and the field
    hexInput = new QLineEdit(this);
    hexInput->setObjectName("hexInput");
    decOutput = new QLineEdit(this);
    decOutput->setObjectName("decOutput");
    decOutput->setReadOnly(true);   // output only: the user copies it, never types in it
    // decOutput->setAlignment(Qt::AlignRight);

    // The two rows share one grid so the columns line up: the input-type label,
    // then a narrow column holding the hex field's 0x prefix (empty in row two),
    // then the fields, then the arrows, then the outputs.
    QGridLayout *rows = new QGridLayout();
    rows->addWidget(hexLabel,  0, 0);

    QLabel *hexPrefix = new QLabel("0x", this);   // in front of the hex field,
    hexPrefix->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    hexPrefix->setContentsMargins(0, 0, 0, 0);   // a little air before the field
    rows->addWidget(hexPrefix, 0, 1);
    rows->addWidget(hexInput,  0, 2);

    QLabel *arrow1 = new QLabel(QChar(0x2192), this);   // the row's "goes to" arrow
    arrow1->setAlignment(Qt::AlignCenter);
    arrow1->setContentsMargins(8, 0, 8, 5);   // air on both sides of the arrow
    rows->addWidget(arrow1,    0, 3);
    rows->addWidget(decOutput, 0, 4);

    // Row two: a decimal number in, its hexadecimal value out (0x-prefixed).
    decInput = new QLineEdit(this);
    decInput->setObjectName("decInput");
    hexOutput = new QLineEdit(this);
    hexOutput->setObjectName("hexOutput");
    hexOutput->setReadOnly(true);   // output only: the user copies it, never types in it
    // hexOutput->setAlignment(Qt::AlignRight);

    QLabel *decLabel = new QLabel("Decimal", this);
    decLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    decLabel->setContentsMargins(0, 0, 6, 0);
    rows->addWidget(decLabel,  1, 0);
    // The decimal field spans the 0x column and the field column: its left edge
    // is flush with the 0x's while its right edge stays at the arrow's.
    rows->addWidget(decInput,  1, 1, 1, 2);

    QLabel *arrow2 = new QLabel(QChar(0x2192), this);   // the row's "goes to" arrow
    arrow2->setAlignment(Qt::AlignCenter);
    arrow2->setContentsMargins(8, 0, 8, 5);   // air on both sides of the arrow
    rows->addWidget(arrow2,    1, 3);
    rows->addWidget(hexOutput, 1, 4);
    rows->setHorizontalSpacing(0);   // columns touch; the air is each label's own margin
    rows->setColumnStretch(2, 1);   // expanding the window splits the extra width...
    rows->setColumnStretch(4, 1);   // ...evenly between the input column and the output column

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
    // Only digits (a-f in either case) — the Hex prefix is a label, not typed text.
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
