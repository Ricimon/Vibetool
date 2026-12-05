#include "google_translate.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QTextEdit>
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

GoogleTranslatePage::GoogleTranslatePage(QWidget *parent)
    : QWidget(parent), nam(nullptr), fromBox(nullptr), toBox(nullptr),
      input(nullptr), translateBtn(nullptr), output(nullptr), errorLine(nullptr)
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

    input = new QTextEdit(this);
    input->setPlaceholderText("Type something");
    // Plain text only: dropped or pasted formatted text must not bring its colors
    // and styles into the field - the translation request carries plain text anyway.
    input->setAcceptRichText(false);

    // The answer goes here; read-only because the page is the one that writes it.
    output = new QTextEdit(this);
    output->setReadOnly(true);
    output->setPlaceholderText("Translation");

    translateBtn = new QPushButton("Translate", this);

    QHBoxLayout *langRow = new QHBoxLayout();
    langRow->addWidget(fromBox);
    langRow->addWidget(toBox);
    langRow->addStretch();          // the language boxes hug the left, the button the right edge
    langRow->addWidget(translateBtn);

    errorLine = new QLabel(this);
    errorLine->setStyleSheet("color: red;");
    errorLine->setWordWrap(true);
    errorLine->hide();              // a failure line appears only when something failed

    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->addWidget(content);
    layout->addWidget(input);
    layout->addLayout(langRow);
    layout->addWidget(output);
    layout->addWidget(errorLine);   // beneath the output (hidden unless there is a failure)

    nam = new QNetworkAccessManager(this);   // parented: in-flight requests die with the page
    QObject::connect(translateBtn, &QPushButton::clicked, this, [this]() { doTranslate(); });
}

void GoogleTranslatePage::doTranslate()
{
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
    body.addQueryItem("sl", fromBox->currentData().toString());
    body.addQueryItem("tl", toBox->currentData().toString());
    body.addQueryItem("q", text);

    QNetworkReply *reply = nam->post(request, body.toString(QUrl::FullyEncoded).toUtf8());
    // The answer arrives on finished; the page's lifetime owns it - if the user
    // goes Home mid-request, this object disconnects with the page and the
    // network manager cleans the request up.
    QObject::connect(reply, &QNetworkReply::finished, this, [this, reply]() {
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
    });
}
