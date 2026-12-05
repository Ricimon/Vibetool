#include "google_translate.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFontMetrics>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QRadioButton>
#include <QResizeEvent>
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

// "src" + "Chinese (Simplified)" becomes "srcChineseSimplified": a stable name per radio.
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

// Which quick pick the detected language belongs to - or none.
static const char *quickSelectCode(const QString &sl)
{
    if (sl == "en")
        return "en";
    if (sl == "ja")
        return "ja";
    if (sl == "zh-TW")
        return "zh-TW";
    if (sl == "zh" || sl == "zh-CN")
        return "zh-CN";   // a plain zh reading counts as Simplified
    return nullptr;
}

// The label for a language code; outside the list the code itself is shown.
static QString languageLabel(const QString &code)
{
    for (const Language &lang : commonLanguages)
        if (QString::fromLatin1(lang.code) == code)
            return QString::fromLatin1(lang.label);
    return code;
}

// The input box with its clear button parked at the top-right corner. The button
// floats above the text box, so its position is re-parked on every resize.
class InputArea : public QWidget
{
public:
    explicit InputArea(QWidget *parent) : QWidget(parent) {}

    QPushButton *clearBtn = nullptr;   // parked by resizeEvent

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        if (clearBtn)
            clearBtn->move(width() - clearBtn->sizeHint().width() - 4, 4);
    }
};

GoogleTranslatePage::GoogleTranslatePage(QWidget *parent)
    : QWidget(parent), nam(nullptr), fromBox(nullptr), toBox(nullptr),
      input(nullptr), debounceTimer(nullptr), output(nullptr), errorLine(nullptr),
      srcRadios{}, dstRadios{}, srcAutoRadio(nullptr), autoLanded(false),
      programmaticChange(false)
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

    input = new QTextEdit(this);
    input->setPlaceholderText("Type something");
    // Plain text only: dropped or pasted formatted text must not bring its colors
    // and styles into the field - the translation request carries plain text anyway.
    input->setAcceptRichText(false);

    // The clear button parks at the top-right corner of the input box, floating
    // above it; clicking it empties the field - which also cancels a pending send.
    InputArea *inputArea = new InputArea(this);
    {
        QVBoxLayout *areaLayout = new QVBoxLayout(inputArea);
        areaLayout->setContentsMargins(0, 0, 0, 0);
        areaLayout->addWidget(input);
    }
    QPushButton *clearBtn = new QPushButton("Clear", inputArea);
    clearBtn->setObjectName(QStringLiteral("clearButton"));
    clearBtn->resize(clearBtn->sizeHint());   // natural size, before it is parked
    inputArea->clearBtn = clearBtn;
    connect(clearBtn, &QPushButton::clicked, this, [this]() { input->clear(); });

    // The answer goes here; read-only because the page is the one that writes it.
    output = new QTextEdit(this);
    output->setReadOnly(true);
    output->setPlaceholderText("Translation");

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
    QVBoxLayout *dstColumn = new QVBoxLayout();

    // The auto-detect pick leads the source column; it mirrors index 0 of the box.
    srcAutoRadio = new QRadioButton("Auto detect", this);
    srcAutoRadio->setObjectName(QStringLiteral("srcAutoDetect"));
    srcColumn->addWidget(srcAutoRadio);
    srcPicks->addButton(srcAutoRadio);
    connect(srcAutoRadio, &QRadioButton::clicked, this, [this]() { quickPick(fromBox, "auto"); });

    for (size_t i = 0; i < sizeof(quickLangs) / sizeof(*quickLangs); ++i) {
        const QuickLang &lang = quickLangs[i];
        const char *code = lang.code;

        QRadioButton *src = new QRadioButton(QString::fromLatin1(lang.label), this);
        src->setObjectName(radioName("src", lang.label));
        srcColumn->addWidget(src);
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

    QHBoxLayout *inputRow = new QHBoxLayout();
    inputRow->addWidget(inputArea);
    inputRow->addLayout(srcColumn);

    QHBoxLayout *outputRow = new QHBoxLayout();
    outputRow->addWidget(output);
    outputRow->addLayout(dstColumn);

    QHBoxLayout *langRow = new QHBoxLayout();
    langRow->addWidget(fromBox);
    langRow->addWidget(toBox);
    langRow->addStretch();          // the language boxes hug the left

    errorLine = new QLabel(this);
    errorLine->setStyleSheet("color: red;");
    errorLine->setWordWrap(true);
    errorLine->hide();              // a failure line appears only when something failed

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(content);
    layout->addLayout(inputRow);
    layout->addLayout(langRow);
    layout->addLayout(outputRow);
    layout->addWidget(errorLine);   // beneath the output (hidden unless there is a failure)

    nam = new QNetworkAccessManager(this);   // parented: in-flight requests die with the page
    QObject::connect(debounceTimer, &QTimer::timeout, this, [this]() { doTranslate(); });

    // The combos are the truth: whatever set them (a user, or detection below),
    // the radio buttons mirror what is picked. A change we started ourselves
    // skips the "user moved it" part.
    connect(fromBox, &QComboBox::currentIndexChanged, this, [this](int) {
        if (!programmaticChange)
            autoLanded = false;
        syncRadios();
    });
    connect(toBox, &QComboBox::currentIndexChanged, this, [this](int) { syncRadios(); });

    // The input translates itself: any change restarts the one-second countdown;
    // a cleared input cancels it and starts fresh - plain "Auto detect", nothing
    // detection picked.
    connect(input, &QTextEdit::textChanged, this, [this]() {
        if (input->toPlainText().isEmpty()) {
            debounceTimer->stop();
            resetForNewRequest();
            return;
        }
        debounceTimer->start();
    });

    syncRadios();   // the boxes already hold languages: mirror them on first show
}

void GoogleTranslatePage::quickPick(QComboBox *box, const char *code)
{
    autoLanded = false;   // from here on the choice is the user's, not detection's
    programmaticChange = true;
    box->setCurrentIndex(indexForCode(box, QString::fromLatin1(code)));
    programmaticChange = false;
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

// The endpoint reports what it worked out of an auto-detect request. Keep that
// on the auto entry - "Auto detect - Japanese" - and, when it is one of the
// quick picks, land the box on it.
void GoogleTranslatePage::noteDetected(const QString &sl)
{
    if (sl.isEmpty())
        return;
    programmaticChange = true;
    fromBox->setItemText(0, QStringLiteral("Auto detect - ") + languageLabel(sl));
    const char *code = quickSelectCode(sl);
    if (code && fromBox->currentIndex() == 0) {   // still on auto: land on the pick
        autoLanded = true;
        fromBox->setCurrentIndex(indexForCode(fromBox, QString::fromLatin1(code)));
    }
    programmaticChange = false;
}

// A new request - or a cleared input - starts from plain "Auto detect"; a
// detection pick is undone, but a language the user picked stays put.
void GoogleTranslatePage::resetForNewRequest()
{
    programmaticChange = true;
    fromBox->setItemText(0, QStringLiteral("Auto detect"));
    if (autoLanded) {
        autoLanded = false;
        fromBox->setCurrentIndex(0);
    }
    programmaticChange = false;
}

void GoogleTranslatePage::doTranslate()
{
    resetForNewRequest();   // every request goes out from plain "Auto detect"

    const QString text = input->toPlainText().trimmed();
    if (text.isEmpty())
        return;   // nothing typed yet: no request

    // The exact request the @vitalets/google-translate-api v9 library sends: one
    // POST to the endpoint translate.google.com serves, with no page fetch and no
    // token in front. client=at marks us as a website client; dt=t asks for the
    // sentences split out, dt=rm carries transliteration data along, dj=1 gets
    // plain JSON back instead of deep nested arrays.
    QUrl url(QStringLiteral("https://translate.google.com/translate_a/single?client=at&dt=t&dt=rm&dj=1"));
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader,
                       "application/x-www-form-urlencoded;charset=utf-8");

    // The three form fields the endpoint takes.
    QUrlQuery body;
    const bool autoDetecting = fromBox->currentData().toString() == "auto";
    body.addQueryItem("sl", fromBox->currentData().toString());
    body.addQueryItem("tl", toBox->currentData().toString());
    body.addQueryItem("q", text);

    QNetworkReply *reply = nam->post(request, body.toString(QUrl::FullyEncoded).toUtf8());
    // The answer arrives on finished; the page's lifetime owns it - if the user
    // goes Home mid-request, this object disconnects with the page and the
    // network manager cleans the request up.
    QObject::connect(reply, &QNetworkReply::finished, this, [this, reply, autoDetecting]() {
        reply->deleteLater();

        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError) {
            // 429 is the endpoint's rate limit: say so plainly instead of
            // presenting it as a local failure.
            const QString message = (status == 429)
                ? QStringLiteral("Rate limited by translate.google.com - wait a moment and try again.")
                : QStringLiteral("Translation failed: ") + reply->errorString();
            output->setPlainText(QString());
            errorLine->setText(message);
            errorLine->show();
            return;
        }

        // The answer is JSON: {"sentences":[{"trans":...,"orig":...}, ...], ...}.
        // Take each sentence's "trans" string and join them into the result.
        QJsonParseError parseError;
        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll(), &parseError);
        if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
            output->setPlainText(QString());
            errorLine->setText("No translation returned.");
            errorLine->show();
            return;
        }

        QString result;
        const QJsonArray sentences = doc.object().value("sentences").toArray();
        for (const QJsonValue &value : sentences) {
            const QJsonObject sentence = value.toObject();
            if (sentence.contains("trans"))
                result += sentence.value("trans").toString();
        }
        if (result.isEmpty()) {
            output->setPlainText(QString());
            errorLine->setText("No translation returned.");
            errorLine->show();
            return;
        }

        output->setPlainText(result);
        errorLine->hide();   // a stale failure line from before would mislead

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
