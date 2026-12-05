#pragma once

#include <QWidget>

#include <QString>

class QComboBox;
class QLabel;
class QTimer;
class QRadioButton;
class QTextEdit;
class QNetworkAccessManager;

// The Google Translate sub-page. Type text and pick a source (or let the server
// detect it) and target language: a second after typing goes quiet the page
// POSTs the text to the translate.google.com endpoint the website itself uses -
// the same single request the @vitalets/google-translate-api v9 library sends
// (no page fetch, no tokens) - and shows the sentences that come back beneath
// the input.
class GoogleTranslatePage : public QWidget
{
    Q_OBJECT

public:
    explicit GoogleTranslatePage(QWidget *parent = nullptr);

private:
    void doTranslate();   // fire the request for the current text; the answer arrives on finished
    void quickPick(QComboBox *box, const char *code);   // a radio was clicked: use that language
    void syncRadios();    // mirror both combos onto the quick-pick radio buttons
    void noteDetected(const QString &sl);   // server worked out the source of an auto request
    void resetForNewRequest();   // plain "Auto detect" again, detection pick undone

    QNetworkAccessManager *nam;     // parented here: in-flight requests die with the page
    QComboBox *fromBox;             // source language; index 0 = auto-detect by the server
    QComboBox *toBox;               // target language
    QTextEdit *input;               // what to translate
    QTimer *debounceTimer;          // one-shot: the request goes out a second after the last keystroke
    QTextEdit *output;              // the translated text (read-only)
    QLabel *errorLine;              // red line beneath the output, hidden unless something failed

    QRadioButton *srcRadios[4];     // quick picks right of the input, one per QuickLang
    QRadioButton *dstRadios[4];     // quick picks right of the output
    QRadioButton *srcAutoRadio;     // the "Auto detect" pick, source side only
    bool autoLanded;                // true: the source pick was set by detection, not the user
    bool programmaticChange;        // guard: a combo change we started is not a user pick
};
