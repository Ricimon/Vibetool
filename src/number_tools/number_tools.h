#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;

// The number tools sub-page: two conversion rows. Row one takes a hexadecimal
// number (its field is prefixed with 0x) and shows the decimal conversion to
// its right; row two takes a decimal number and shows the hexadecimal
// conversion (0x-prefixed) to its right. Each output updates live while you
// type; an empty or invalid input leaves it empty. Values are 64-bit: a
// longer digit string is simply not a value.
class NumberToolsPage : public QWidget
{
    Q_OBJECT

public:
    explicit NumberToolsPage(QWidget *parent = nullptr);

private:
    void updateDecOutput();   // row one: hex input -> the decimal value shown to its right
    void updateHexOutput();   // row two: decimal input -> the 0x-prefixed hex shown to its right

    QLineEdit *hexInput = nullptr;    // row one's field (the 0x is a prefix label, not typed text)
    QLineEdit *decOutput = nullptr;   // row one's output: the decimal conversion (read-only, copyable)
    QLineEdit *decInput = nullptr;    // row two's field (plain decimal digits)
    QLineEdit *hexOutput = nullptr;   // row two's output: the hexadecimal conversion (read-only, copyable)
};
