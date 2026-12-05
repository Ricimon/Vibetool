#pragma once

#include <QWidget>

class QComboBox;
class QLabel;
class QPushButton;
class QTextEdit;
class QNetworkAccessManager;

// The Google Translate sub-page. Type text, pick a source (or let the server
// detect it) and target language, press Translate: the page POSTs the text to
// the translate.google.com endpoint the website itself uses - the same single
// request the @vitalets/google-translate-api v9 library sends (no page fetch,
// no tokens) - and shows the sentences that come back beneath the input.
class GoogleTranslatePage : public QWidget
{
    Q_OBJECT

public:
    explicit GoogleTranslatePage(QWidget *parent = nullptr);

private:
    void doTranslate();   // fire the request for the current text; the answer arrives on finished

    QNetworkAccessManager *nam;     // parented here: in-flight requests die with the page
    QComboBox *fromBox;             // source language; index 0 = auto-detect by the server
    QComboBox *toBox;               // target language
    QTextEdit *input;               // what to translate
    QPushButton *translateBtn;
    QTextEdit *output;              // the translated text (read-only)
    QLabel *errorLine;              // red line beneath the output, hidden unless something failed
};
