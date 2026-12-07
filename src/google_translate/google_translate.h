#pragma once

#include <QWidget>

#include <QByteArray>
#include <QString>

class QCheckBox;
class QComboBox;
class QPushButton;
class QLabel;
class QTimer;
class QRadioButton;
class QTextEdit;
class QNetworkAccessManager;
class QNetworkReply;

// The Google Translate sub-page. Type text and pick a source (or let the server
// detect it) and target language: a second after typing goes quiet the page
// POSTs the text to the translate.google.com endpoint the website itself uses -
// the same single request the @vitalets/google-translate-api v9 library sends
// (no page fetch, no tokens) - and shows the sentences that come back beneath
// the input. When the endpoint also carries readings for a sentence they show
// under the boxes: source reading under the input, target reading under the
// output. Requests go out direct by default; the "Use proxy" checkbox right of
// the target box routes them through a public egress from
// free-proxy-list.net, which a request fetches itself when the last
// fetched list is missing, every entry of it proved out, or it is more than
// 60 seconds old. A successful egress stays the pool's head and is tried
// first again by the next request; an egress leaves only on failure.
class GoogleTranslatePage : public QWidget
{
    Q_OBJECT

public:
    explicit GoogleTranslatePage(QWidget *parent = nullptr);

private:
    void doTranslate();   // fire the request for the current text; the answer arrives on finished
    void abandonOutstandingSend();   // cancel every part of the ongoing send, if any: its landings then bail out
    void sendTranslation(QNetworkAccessManager *mgr, const QByteArray &form,
                         const QString &egress, const QString &sentText, bool autoDetecting,
                         int refetchesLeft, int gen);   // one POST; egress empty = direct
    void noteSearching();   // bottom line: egress wanted, none in hand yet
    void quickPick(QComboBox *box, const char *code);   // a radio was clicked: use that language
    void syncRadios();    // mirror both combos onto the quick-pick radio buttons
    void noteDetected(const QString &sl);   // label the auto entry with what the server worked out
    void resetForNewRequest();   // plain "Auto detect" again
    void noteTryingEgress(const QString &egress);   // bottom line: this egress is being used right now
    void noteUsedEgress(const QString &egress);   // bottom line: the last answer came through this one
    void noteNoFunctionalProxy();   // bottom line: no usable egress (+ the retry button)

    QNetworkAccessManager *nam = nullptr;     // parented here: in-flight requests die with the page
    QNetworkAccessManager *proxyNam = nullptr;   // proxy-mode posts only; its egress changes per request
    QComboBox *fromBox = nullptr;             // source language; index 0 = auto-detect by the server
    QComboBox *toBox = nullptr;               // target language
    QCheckBox *useProxyCheck = nullptr;       // right of the target box: route through a public egress
    QTextEdit *input = nullptr;               // what to translate
    QTimer *debounceTimer = nullptr;          // one-shot: the request goes out a second after the last keystroke
    QTextEdit *output = nullptr;              // the translated text (read-only)
    QLabel *srcReading = nullptr;             // source reading under the input, hidden unless sent by the endpoint
    QLabel *dstReading = nullptr;             // target reading under the output, hidden unless sent by the endpoint
    QLabel *errorLine = nullptr;              // red line beneath the output, hidden unless something failed
    QLabel *proxyStatus = nullptr;            // bottom line while proxy mode is on: what the egress path is doing
    QPushButton *retryButton = nullptr;       // right of that line; only when no usable egress came through
    int requestGeneration = 0;                // bumped when an ongoing send is superseded or cancelled: its finished handlers then bail
    QNetworkReply *inFlightReply = nullptr;   // the live reply of the ongoing send, if any (there is at most one)
    bool egressRefreshRunning = false;        // a list refresh fetch is inside its nested loop right now
    QString lastTranslatedText;               // what the visible translation was made from ("" = nothing shows)
    bool pendingProxySend = false;            // proxy was opted into while a request is still settling

    QRadioButton *srcRadios[4] = {};          // quick picks right of the input, one per QuickLang
    QRadioButton *dstRadios[4] = {};          // quick picks right of the output
    QRadioButton *srcAutoRadio = nullptr;     // the "Auto detect" pick, source side only
};
