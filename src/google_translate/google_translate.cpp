#include "google_translate.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDropEvent>
#include <QMimeData>
#include <QEventLoop>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QElapsedTimer>
#include <QFont>
#include <QFontMetrics>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QTextEdit>
#include <QTimer>
#include <QUrlQuery>
#include <QVBoxLayout>

// One entry of the language list: the code the endpoint understands and the
// label shown in the combo boxes.
struct Language { const char *code; const char *label; };

const Language commonLanguages[] = {
    {"en", "English"},
    {"de", "German"},
    {"es", "Spanish"},
    {"fr", "French"},
    {"it", "Italian"},
    {"pt", "Portuguese"},
    {"nl", "Dutch"},
    {"ru", "Russian"},
    {"ja", "Japanese"},
    {"ko", "Korean"},
    {"zh-CN", "Chinese (Simplified)"},
    {"zh-TW", "Chinese (Traditional)"},
    {"ar", "Arabic"},
};

// The quick picks beside each text box: the language code the combos use and
// the label on the radio buttons.
struct QuickLang { const char *code; const char *label; };

const QuickLang quickLangs[] = {
    {"en", "English"},
    {"zh-CN", "Chinese (Simplified)"},
    {"zh-TW", "Chinese (Traditional)"},
    {"ja", "Japanese"},
};

// The endpoint both paths POST to: dt=t splits sentences, dt=rm carries readings,
// dj=1 answers in plain JSON.
static const char *const kSingleEndpoint =
    "https://translate.google.com/translate_a/single?client=at&dt=t&dt=rm&dj=1";

// Public egresses for proxy mode, fetched on demand instead of mined in the
// background: a translation request refreshes the list itself when there is
// none yet, every entry of the last fetch proved out, or it is more than 60
// seconds old. The state outlives any single page so entries and age survive Home
// round trips; only the main thread ever touches it.
struct EgressPool
{
    // The candidate egresses, head first: a request tries the head. An egress stays in
    // the pool after a success - it is the one to try again next - and is dropped only
    // when an attempt through it proves it not to work.
    QStringList remaining;
    QElapsedTimer sinceFetch; // ages the last fetch
    bool haveList = false;

    bool needsRefresh() const
    {
        return !haveList || remaining.isEmpty() || sinceFetch.elapsed() > 60000;
    }

    QString front() const   // the head, left in place: the egress a request will try
    {
        if (remaining.isEmpty())
            return {};
        return remaining.first();
    }

    void drop(const QString &egress)   // proven not to work: out of the pool wherever it sits
    {
        remaining.removeAll(egress);
    }

    void adopt(const QStringList &egresses)
    {
        remaining = egresses;
        haveList = !egresses.isEmpty();
        sinceFetch.start();
    }
};

inline EgressPool& egressPool()
{
    static EgressPool pool;
    return pool;
}

static const QRegularExpression kProxyCandidate(
    QStringLiteral("hd-ip'>([0-9]{1,3}(?:\\.[0-9]{1,3}){3}:[0-9]+)"));

// Fetch the list now and hand its entries to the pool. Direct connection: the
// list page is not reachable through the very proxies it lists.
static bool refreshEgressList()
{
    QNetworkAccessManager nam;   // stack-local: this fetch belongs to the request that asked
    QNetworkRequest request(QUrl(QStringLiteral("https://free-proxy-list.net/google-proxy.html")));
    QEventLoop loop;
    QTimer::singleShot(15000, &loop, &QEventLoop::quit);
    QNetworkReply *reply = nam.get(request);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();
    const QByteArray listHtml = reply->readAll();
    reply->deleteLater();

    QStringList candidates;   // in page order: requests walk the list top to bottom
    for (auto it = kProxyCandidate.globalMatch(QString::fromUtf8(listHtml)); it.hasNext();) {
        const QString egress = it.next().captured(1);
        if (!candidates.contains(egress))
            candidates.append(egress);
    }
    egressPool().adopt(candidates);
    return !candidates.isEmpty();
}

static QString radioName(const char *prefix, const char *label)
{
    QString name = QLatin1String(prefix);
    for (const QChar &ch : QString::fromLatin1(label))
        if (!ch.isSpace() && ch != QLatin1Char('(') && ch != QLatin1Char(')'))
            name += ch;
    return name;
}

static int indexForCode(const QComboBox *box, const QString &code)
{
    for (int i = 0; i < box->count(); ++i)
        if (box->itemData(i).toString() == code)
            return i;
    return -1;
}

// The label for a language code; outside the list the code itself is shown.
static QString languageLabel(const QString &code)
{
    for (const Language &lang : commonLanguages)
        if (QString::fromLatin1(lang.code) == code)
            return QString::fromLatin1(lang.label);
    return code;
}

// The input edit is a QTextEdit that replaces on drop: dropped text clears the field and
// then takes in the text - a drop never lands inside a half-typed sentence the way the
// plain-text default would.
class InputEdit : public QTextEdit
{
public:
    explicit InputEdit(QWidget *parent = nullptr) : QTextEdit(parent) {}

protected:
    void dropEvent(QDropEvent *event) override
    {
        const QMimeData *mime = event->mimeData();
        if (mime && mime->hasText()) {
            clear();
            setPlainText(mime->text());
            return;   // the replace stands: no default caret insertion after it
        }
        QTextEdit::dropEvent(event);
    }
};


GoogleTranslatePage::GoogleTranslatePage(QWidget *parent)
    : QWidget(parent)
{
    QLabel *content = new QLabel("Google Translate", this);
    content->setAlignment(Qt::AlignCenter);

    // Source language: index 0 is "Auto detect" - the server works out the
    // input language itself (sl=auto). The target box is a plain language.
    fromBox = new QComboBox(this);
    fromBox->addItem("Auto detect", QStringLiteral("auto"));
    toBox = new QComboBox(this);
    for (const Language &lang : commonLanguages) {
        fromBox->addItem(QString::fromLatin1(lang.label), QString::fromLatin1(lang.code));
        toBox->addItem(QString::fromLatin1(lang.label), QString::fromLatin1(lang.code));
    }

    // The auto entry is the longest text the source box ever shows -
    // "Auto detect - <language>" - and Qt sizes the box from its initial items,
    // so give it a minimum for that form: the box's own frame-and-arrow overhead
    // (its hint minus its widest initial item) plus the longest auto entry text.
    {
        const QFontMetrics fm(fromBox->font());
        int widestItem = 0;
        for (int i = 0; i < fromBox->count(); ++i)
            widestItem = qMax(widestItem, fm.boundingRect(fromBox->itemText(i)).width());
        const int overhead = qMax(0, fromBox->sizeHint().width() - widestItem);

        QString widestLabel;
        for (const Language &lang : commonLanguages)
        {
            const QString label = QString::fromLatin1(lang.label);
            if (fm.boundingRect(label).width() > fm.boundingRect(widestLabel).width())
                widestLabel = label;
        }
        fromBox->setMinimumWidth(overhead + fm.boundingRect(QStringLiteral("Auto detect - ") + widestLabel).width());
    }

    // The target box never carries the auto entry, but it keeps the source width so
    // the two stay aligned in their row.
    toBox->setMinimumWidth(fromBox->minimumWidth());

    input = new InputEdit(this);
    input->setPlaceholderText("Type something");
    // Plain text only: dropped or pasted formatted text must not bring its colors
    // and styles into the field - the translation request carries plain text anyway.
    input->setAcceptRichText(false);

    // The text itself sits larger than the rest of the page: 1.5x the normal size -
    // only these two boxes, not the reading lines beneath them.
    QFont bigFont = font();
    if (bigFont.pointSizeF() > 0)
        bigFont.setPointSizeF(bigFont.pointSizeF() * 1.5);
    else if (bigFont.pixelSize() > 0)
        bigFont.setPixelSize(int(bigFont.pixelSize() * 1.5));
    input->setFont(bigFont);

    // The clear button leads the column right of the input: top flush with the
    // field, the source picks stacked beneath it; clicking it empties the field -
    // which also cancels a pending send.
    QPushButton *clearBtn = new QPushButton("Clear", this);
    clearBtn->setObjectName(QStringLiteral("clearButton"));
    connect(clearBtn, &QPushButton::clicked, this, [this]() { input->clear(); });

    // The answer goes here; read-only because the page is the one that writes it.
    output = new QTextEdit(this);
    output->setReadOnly(true);
    output->setPlaceholderText("Translation");
    output->setFont(bigFont);

    // Readings, when the endpoint sends them (dt=rm): a quiet line under each box.
    // Hidden unless the answer actually carries one for this text and pair.
    srcReading = new QLabel(this);
    srcReading->setObjectName(QStringLiteral("srcReading"));
    dstReading = new QLabel(this);
    dstReading->setObjectName(QStringLiteral("dstReading"));
    for (QLabel *reading : {srcReading, dstReading}) {
        reading->setStyleSheet("color: #7a7a7a;");
        reading->setWordWrap(true);
        reading->hide();
    }

    // The input translates itself; the timer is one-shot, so a burst of keystrokes
    // ends in one request - the send waits a second after typing goes quiet.
    debounceTimer = new QTimer(this);
    debounceTimer->setSingleShot(true);
    debounceTimer->setInterval(1000);

    // Quick picks beside each text box: source languages right of the input,
    // target languages right of the output. Not exclusive with each other on
    // purpose - when the box holds any other language, all of them sit off.
    QButtonGroup *srcPicks = new QButtonGroup(this);
    srcPicks->setExclusive(false);
    QButtonGroup *dstPicks = new QButtonGroup(this);
    dstPicks->setExclusive(false);
    QVBoxLayout *srcColumn = new QVBoxLayout();
    srcColumn->addWidget(clearBtn);   // first in the column: above the source picks
    srcColumn->addStretch();
    QVBoxLayout *dstColumn = new QVBoxLayout();

    // The auto-detect pick leads the source column; it mirrors index 0 of the box.
    srcAutoRadio = new QRadioButton("Auto detect", this);
    srcAutoRadio->setObjectName(QStringLiteral("srcAutoDetect"));
    srcColumn->addWidget(srcAutoRadio);
    srcColumn->addStretch();
    srcPicks->addButton(srcAutoRadio);
    connect(srcAutoRadio, &QRadioButton::clicked, this, [this]() { quickPick(fromBox, "auto"); });

    for (size_t i = 0; i < sizeof(quickLangs) / sizeof(*quickLangs); ++i) {
        const QuickLang &lang = quickLangs[i];
        const char *code = lang.code;

        QRadioButton *src = new QRadioButton(QString::fromLatin1(lang.label), this);
        src->setObjectName(radioName("src", lang.label));
        srcColumn->addWidget(src);
        srcColumn->addStretch();
        srcPicks->addButton(src);
        srcRadios[i] = src;
        connect(src, &QRadioButton::clicked, this, [this, code]() { quickPick(fromBox, code); });

        QRadioButton *dst = new QRadioButton(QString::fromLatin1(lang.label), this);
        dst->setObjectName(radioName("dst", lang.label));
        dstColumn->addWidget(dst);
        dstPicks->addButton(dst);
        dstRadios[i] = dst;
        connect(dst, &QRadioButton::clicked, this, [this, code]() { quickPick(toBox, code); });
    }

    // Each reading sits inside the row of its box, in a block stacked under the
    // box itself - so it can never run past the box's right edge, and both wrap
    // at exactly the width the text above them does.
    QVBoxLayout *srcBlock = new QVBoxLayout();
    srcBlock->addWidget(input);
    srcBlock->addWidget(srcReading);   // hidden unless the answer carries one

    QVBoxLayout *dstBlock = new QVBoxLayout();
    dstBlock->addWidget(output);
    dstBlock->addWidget(dstReading);   // hidden unless the answer carries one

    QHBoxLayout *inputRow = new QHBoxLayout();
    inputRow->addLayout(srcBlock);
    inputRow->addLayout(srcColumn);

    QHBoxLayout *outputRow = new QHBoxLayout();
    outputRow->addLayout(dstBlock);
    outputRow->addLayout(dstColumn);

    // Right of the target box: opt in to routing through a public egress. Off by
    // default - direct requests are the normal path and the page does not touch
    // any proxy until this is checked.
    useProxyCheck = new QCheckBox("Use proxy", this);
    useProxyCheck->setObjectName(QStringLiteral("useProxyCheckbox"));
    useProxyCheck->setToolTip(
        QStringLiteral("Route requests through a public egress from free-proxy-list.net "
                       "instead of connecting directly."));

    QHBoxLayout *langRow = new QHBoxLayout();
    langRow->addWidget(fromBox);
    langRow->addWidget(toBox);
    langRow->addWidget(useProxyCheck);
    langRow->addStretch();          // the language boxes hug the left

    errorLine = new QLabel(this);
    errorLine->setStyleSheet("color: red;");
    errorLine->setWordWrap(true);
    errorLine->hide();              // a failure line appears only when something failed

    // Proxy-path status, at the bottom of the page and visible only while proxy
    // mode is on: what the egress path is doing right now, or how the last
    // attempt went. The retry button belongs to exactly one state - no usable
    // egress came through - where clicking it starts the flow over.
    proxyStatus = new QLabel(this);
    proxyStatus->setObjectName(QStringLiteral("proxyStatus"));
    proxyStatus->hide();
    retryButton = new QPushButton("Retry", this);
    retryButton->setObjectName(QStringLiteral("retryProxyButton"));
    retryButton->hide();
    QHBoxLayout *statusRow = new QHBoxLayout();
    statusRow->addWidget(proxyStatus);
    statusRow->addWidget(retryButton);
    statusRow->addStretch();

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(content);
    layout->addLayout(inputRow);   // the source reading rides inside this row, under the input
    layout->addLayout(langRow);
    layout->addLayout(outputRow);   // the target reading rides inside this row, under the output
    layout->addWidget(errorLine);   // beneath the output (hidden unless there is a failure)
    layout->addLayout(statusRow);   // bottom line: proxy state while proxy mode is on

    nam = new QNetworkAccessManager(this);   // parented: in-flight requests die with the page
    proxyNam = new QNetworkAccessManager(this);   // proxy posts only; a different egress may apply
    QObject::connect(debounceTimer, &QTimer::timeout, this, [this]() { doTranslate(); });

    // Checking the box: if the input holds something whose own translation is not
    // on display yet (stale or nothing), send it out now - through proxy, since
    // that is what was just opted into. A request that is still settling gets a
    // retry here only if it does not land; unchecking hides the bottom line.
    QObject::connect(useProxyCheck, &QCheckBox::toggled, this, [this](bool on) {
        if (!on) {
            pendingProxySend = false;
            proxyStatus->clear();
            proxyStatus->hide();
            retryButton->hide();
            return;
        }
        const QString text = input->toPlainText().trimmed();
        if (text.isEmpty() || text == lastTranslatedText)
            return;   // nothing to send, or the visible translation is already that one
        if (egressRefreshRunning || inFlightReply)
            pendingProxySend = true;   // let it settle; this handler re-fires if it fails
        else
            doTranslate();
    });
    QObject::connect(retryButton, &QPushButton::clicked, this, [this]() { doTranslate(); });

    // The combos are the truth: whatever set them (a user, or detection below),
    // the radio buttons mirror what is picked. A change we started ourselves
    // skips the "user moved it" part.
    // The source pick is a new translation request for whatever sits in the field:
    // picking a language sends it out again - unless auto-detect has already worked
    // out that very language, where the answer on screen was made with exactly
    // those settings and nothing changes.
    connect(fromBox, &QComboBox::currentIndexChanged, this, [this](int) {
        syncRadios();
        const int index = fromBox->currentIndex();
        if (index != 0 && fromBox->itemText(0) == QStringLiteral("Auto detect - ") + languageLabel(fromBox->itemData(index).toString()))
            return;   // that is the language auto-detect worked out: keep the answer we have
        debounceTimer->stop();   // this send covers the current text: no queued keystroke send after it
        doTranslate();
    });
    connect(toBox, &QComboBox::currentIndexChanged, this, [this](int) { syncRadios(); });

    // The input translates itself: any change restarts the one-second countdown;
    // a cleared input cancels it, clears the answer and failure line, and starts
    // fresh - plain "Auto detect".
    connect(input, &QTextEdit::textChanged, this, [this]() {
        if (input->toPlainText().isEmpty()) {
            debounceTimer->stop();
            abandonOutstandingSend();   // a send in the air is dead too: no stale answer re-writes the cleared page
            resetForNewRequest();
            output->setPlainText(QString());
            srcReading->hide();
            dstReading->hide();
            errorLine->hide();
            proxyStatus->clear();
            proxyStatus->hide();
            retryButton->hide();
            lastTranslatedText.clear();
            return;
        }
        debounceTimer->start();
    });

    syncRadios();   // the boxes already hold languages: mirror them on first show
}

void GoogleTranslatePage::quickPick(QComboBox *box, const char *code)
{
    box->setCurrentIndex(indexForCode(box, QString::fromLatin1(code)));
    syncRadios();   // also when the index did not move: a re-click must still land
}

void GoogleTranslatePage::syncRadios()
{
    const QString srcCode = fromBox->currentData().toString();
    const QString dstCode = toBox->currentData().toString();
    for (size_t i = 0; i < sizeof(quickLangs) / sizeof(*quickLangs); ++i) {
        const QString code = QString::fromLatin1(quickLangs[i].code);
        srcRadios[i]->setChecked(srcCode == code);
        dstRadios[i]->setChecked(dstCode == code);
    }
    srcAutoRadio->setChecked(srcCode == "auto");   // the auto entry is source-side only
}

// The endpoint reports what it worked out of an auto-detect request. It only
// labels the auto entry - "Auto detect - Japanese" - and leaves the box on
// auto-detect.
void GoogleTranslatePage::noteDetected(const QString &sl)
{
    if (sl.isEmpty())
        return;
    fromBox->setItemText(0, QStringLiteral("Auto detect - ") + languageLabel(sl));
}

// A new request - or a cleared input - starts from plain "Auto detect".
void GoogleTranslatePage::resetForNewRequest()
{
    fromBox->setItemText(0, QStringLiteral("Auto detect"));
}

// Cancel every part of the send this page has on its way right now: the generation
// bump makes any answer it still owes bail out without landing anything, and the
// live reply is aborted where there is one. A list refresh cannot be stopped mid-loop -
// its continuation sees the bumped generation and hands back to doTranslate for whatever
// the box holds now, which may be nothing, in which case that hand-off quietly does not start.
void GoogleTranslatePage::abandonOutstandingSend()
{
    requestGeneration++;
    pendingProxySend = false;   // it belonged to the send that just died
    if (inFlightReply) {
        inFlightReply->abort();
        inFlightReply = nullptr;
    }
}

void GoogleTranslatePage::doTranslate()
{
    resetForNewRequest();   // every request goes out from plain "Auto detect"

    const QString text = input->toPlainText().trimmed();
    if (text.isEmpty())
        return;   // nothing typed yet: no request

    // A send may still be on its way when a new one fires in - the debounce fired for
    // whatever is in the box now. While the previous send is still refreshing the egress
    // list that fetch must run to the end: only its own send is dropped, and the
    // hand-off below starts this one once the list is in. Anything else it has on its
    // way - an egress search, a hop en route - is cancelled outright, so the new text
    // starts clean.
    if (egressRefreshRunning) {
        abandonOutstandingSend();   // drops the previous request's send; the fetch keeps running
        return;                     // its continuation hands back here for the current text
    }
    if (inFlightReply)
        abandonOutstandingSend();

    const int gen = requestGeneration;   // this send runs under that generation

    // The three form fields the endpoint takes.
    QUrlQuery body;
    const bool autoDetecting = fromBox->currentData().toString() == "auto";
    body.addQueryItem("sl", fromBox->currentData().toString());
    body.addQueryItem("tl", toBox->currentData().toString());
    body.addQueryItem("q", text);
    const QByteArray form = body.toString(QUrl::FullyEncoded).toUtf8();

    // Direct is the default. In proxy mode the request refreshes the list itself
    // only when it must: no list yet, every entry of the last fetch proved out, or it
    // more than 60 seconds old. The fetch nests an event loop briefly - a short one -
    // and a send that comes in behind it is dropped above; this hand-off then starts
    // that newer send with the list that just arrived.
    QString egress;
    if (useProxyCheck->isChecked()) {
        if (egressPool().needsRefresh()) {
            noteSearching();   // bottom line: the list is being fetched right now
            egressRefreshRunning = true;
            refreshEgressList();
            egressRefreshRunning = false;
            if (requestGeneration != gen) {
                doTranslate();   // a newer send came in behind the fetch: start it instead
                return;
            }
        }
        egress = egressPool().front();

        if (egress.isEmpty()) {
            pendingProxySend = false;   // this attempt is over; retry is the button's job now
            output->setPlainText(QString());
            srcReading->hide();
            dstReading->hide();
            lastTranslatedText.clear();
            noteNoFunctionalProxy();   // bottom line takes it from here, with the Retry button
            return;
        }
    }

    if (!egress.isEmpty())
        noteTryingEgress(egress);   // bottom line: this egress is being used right now
    sendTranslation(useProxyCheck->isChecked() ? proxyNam : nam, form, egress, text, autoDetecting, 1, gen);
}

void GoogleTranslatePage::noteSearching()
{
    if (!useProxyCheck->isChecked())
        return;
    proxyStatus->setText("Searching for proxy...");
    proxyStatus->show();
    retryButton->hide();
}

void GoogleTranslatePage::noteTryingEgress(const QString &egress)
{
    if (!useProxyCheck->isChecked())
        return;
    proxyStatus->setText("Trying " + egress + "...");
    proxyStatus->show();
    retryButton->hide();
}

void GoogleTranslatePage::noteUsedEgress(const QString &egress)
{
    if (!useProxyCheck->isChecked())
        return;
    proxyStatus->setText("Used proxy " + egress);
    proxyStatus->show();
    retryButton->hide();
}

void GoogleTranslatePage::noteNoFunctionalProxy()
{
    if (!useProxyCheck->isChecked())
        return;
    proxyStatus->setText("No proxies functional");
    proxyStatus->show();
    retryButton->show();
}

void GoogleTranslatePage::sendTranslation(QNetworkAccessManager *mgr, const QByteArray &form,
                                          const QString &egress, const QString &sentText,
                                          bool autoDetecting, int refetchesLeft, int gen)
{
    // The exact request the @vitalets/google-translate-api v9 library sends: one
    // POST to the endpoint translate.google.com serves, with no page fetch and no
    // token in front. client=at marks us as a website client; dt=t asks for the
    // sentences split out, dt=rm carries transliteration data along, dj=1 gets
    // plain JSON back instead of deep nested arrays.
    const QUrl endpoint{QLatin1String(kSingleEndpoint)};
    QNetworkRequest request(endpoint);
    request.setHeader(QNetworkRequest::ContentTypeHeader,
                      "application/x-www-form-urlencoded;charset=utf-8");
    const bool viaProxy = !egress.isEmpty();
    if (viaProxy) {
        // The manager's proxy is snapshotted by each request at start, so setting
        // it right before posting on this manager (proxy posts only) targets
        // exactly this request - in-flight ones keep their own egress.
        const int sep = egress.lastIndexOf(QLatin1Char(':'));
        QNetworkProxy proxy;
        proxy.setType(QNetworkProxy::HttpProxy);
        proxy.setHostName(egress.left(sep));
        proxy.setPort(egress.mid(sep + 1).toUShort());
        mgr->setProxy(proxy);
    }

    QNetworkReply *reply = mgr->post(request, form);
    inFlightReply = reply;   // live until its finished settles it or a newer send aborts it
    if (viaProxy)
        // A dead tunnel would otherwise hold the reply open indefinitely; cut it.
        QTimer::singleShot(25000, reply, [reply]() { reply->abort(); });

    // The answer arrives on finished; the page's lifetime owns it - if the user
    // goes Home mid-request, this object disconnects with the page and the
    // network manager cleans the request up.
    QObject::connect(reply, &QNetworkReply::finished, this,
                     [this, reply, form, egress, sentText, autoDetecting, viaProxy, refetchesLeft, gen]() {
        reply->deleteLater();
        if (gen != requestGeneration)
            return;   // superseded: everything this send owes is dead - nothing of it may land
        if (inFlightReply == reply)
            inFlightReply = nullptr;

        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        // A free egress can break the HTTP stream in ways Qt reports as a protocol
        // error even when it is a 200 with a body that did arrive - so whenever a
        // 200 came back, parse what is there before judging the request failed.
        QJsonDocument doc;
        QString result, srcReadingText, dstReadingText;
        QString echoedOrig;   // the input as the answer's sentence entries echo it back
        bool completeAnswer = true;
        if (status == 200) {
            // The answer is JSON: {"sentences":[{"trans":...,"orig":...}, ...], ...}.
            // Take each sentence's "trans" string and join them into the result.
            QJsonParseError parseError;
            doc = QJsonDocument::fromJson(reply->readAll(), &parseError);
            if (parseError.error == QJsonParseError::NoError && doc.isObject()) {
                // "src_translit" is the source reading, "translit" the target reading
                // of the same sentence - present only when the endpoint has them for
                // this text and language pair.
                const QJsonArray sentences = doc.object().value("sentences").toArray();
                for (const QJsonValue &value : sentences) {
                    const QJsonObject sentence = value.toObject();
                    echoedOrig += sentence.value("orig").toString();
                    // A translated segment carries its share of the input in "orig" and its
                    // translation in "trans"; a reading-only segment carries neither. One that
                    // echoes the input without translating it leaves the answer short.
                    if (sentence.contains("orig")) {
                        const QString trans = sentence.value("trans").toString();
                        if (trans.isEmpty())
                            completeAnswer = false;
                        else
                            result += trans;
                    }
                    if (sentence.contains("src_translit"))
                        srcReadingText += sentence.value("src_translit").toString();
                    if (sentence.contains("translit"))
                        dstReadingText += sentence.value("translit").toString();
                }
            }
        }

        // The answer is for exactly the text sent: each translated segment carries its
        // share of the input in "orig", and read together they give back the whole text.
        // A body cut or swapped in transit over a flaky egress parses fine but does not
        // add up - to this request it is no answer at all, so the attempt fails as such.
        const bool forSentText = echoedOrig.trimmed() == sentText;
        if (result.isEmpty() || !forSentText || !completeAnswer) {
            lastTranslatedText.clear();
            if (viaProxy) {
                // This egress did not deliver a translation: proven not to work, so it is
                // dropped from the pool - the others stay, head first. Walk on for the same
                // text; only when that walks dry does this request refresh the list once -
                // and only then fall back to direct at all.
                egressPool().drop(egress);
                QString next = egressPool().front();
                bool refetched = false;
                if (next.isEmpty() && refetchesLeft > 0) {
                    noteSearching();
                    egressRefreshRunning = true;
                    refetched = refreshEgressList();
                    egressRefreshRunning = false;
                    if (requestGeneration != gen) {
                        doTranslate();   // a newer send came in behind the fetch: start it instead
                        return;
                    }
                    if (refetched)
                        next = egressPool().front();
                }
                if (!next.isEmpty()) {
                    noteTryingEgress(next);
                    sendTranslation(proxyNam, form, next, sentText, autoDetecting,
                                    refetched ? refetchesLeft - 1 : refetchesLeft, gen);
                    return;
                }
                noteNoFunctionalProxy();
                sendTranslation(nam, form, QString(), sentText, autoDetecting, refetchesLeft, gen);
                return;
            }
            // 429 is the endpoint's rate limit: say so plainly instead of
            // presenting it as a local failure.
            const QString message = (status == 429)
                ? QStringLiteral("Rate limited by translate.google.com - wait a moment and try again.")
                : (status == 200)
                    ? QStringLiteral("No translation returned.")
                    : QStringLiteral("Translation failed: ") + reply->errorString();
            output->setPlainText(QString());
            srcReading->hide();
            dstReading->hide();
            errorLine->setText(message);
            errorLine->show();
            // The proxy was opted into while this direct request was still settling:
            // it did not land, so send the same text out through proxy now.
            if (pendingProxySend) {
                pendingProxySend = false;
                doTranslate();
            }
            return;
        }

        lastTranslatedText = sentText;
        pendingProxySend = false;   // whatever prompted it: the text is translated now
        if (viaProxy)
            noteUsedEgress(egress);
        output->setPlainText(result);
        srcReading->setText(srcReadingText);
        srcReading->setVisible(!srcReadingText.isEmpty());
        dstReading->setText(dstReadingText);
        dstReading->setVisible(!dstReadingText.isEmpty());
        errorLine->hide();
        // A shown reading line makes the page taller than the window is: grow the window to
        // its own size hint - the same grow, never shrink the window gets when this page
        // first entered - so the lines take their space from the window instead of stealing
        // it from the boxes and pushing the output box down.
        const QSize windowHint = window()->sizeHint();
        if (windowHint.height() > window()->height())
            window()->resize(window()->width(), windowHint.height());

        if (autoDetecting) {
            // What the server worked out: "src", or the first of ld_result.srclangs.
            QString sl = doc.object().value("src").toString();
            if (sl.isEmpty()) {
                const QJsonArray langs = doc.object().value("ld_result").toObject()
                                                     .value("srclangs").toArray();
                if (!langs.isEmpty())
                    sl = langs.first().toString();
            }
            noteDetected(sl);
        }
    });
}
