#include "translator.h"

#include "appconfig.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QUrl>

namespace {

QString friendlyHttpError(int status, const QString &detail)
{
    QString tip;
    switch (status) {
    case 401:
        tip = QStringLiteral("API Key 无效或已失效（401）");
        break;
    case 402:
        tip = QStringLiteral("账户余额不足（402）");
        break;
    case 422:
        tip = QStringLiteral("请求参数有误（422）");
        break;
    case 429:
        tip = QStringLiteral("请求太频繁了，稍后再试（429）");
        break;
    case 500:
        tip = QStringLiteral("服务端错误（500）");
        break;
    case 503:
        tip = QStringLiteral("服务繁忙，稍后再试（503）");
        break;
    default:
        tip = QStringLiteral("接口返回 HTTP %1").arg(status);
        break;
    }
    const QString extra = detail.simplified();
    if (!extra.isEmpty())
        tip += QStringLiteral("：") + extra.left(160);
    return tip;
}

// 去掉模型偶尔包在译文外面的引号。
QString tidyTranslation(QString text)
{
    text = text.trimmed();
    const auto strip = [&text](const QString &left, const QString &right) {
        if (text.size() >= left.size() + right.size() && text.startsWith(left) && text.endsWith(right))
            text = text.mid(left.size(), text.size() - left.size() - right.size()).trimmed();
    };
    strip(QStringLiteral("\""), QStringLiteral("\""));
    strip(QStringLiteral("'"), QStringLiteral("'"));
    strip(QStringLiteral("“"), QStringLiteral("”"));
    strip(QStringLiteral("「"), QStringLiteral("」"));
    return text;
}

// 模型偶尔会模仿提示词里示例的『输入：…输出：…』格式，把草稿和定稿一起吐出来。
// 这里只保留最后一个『输出：』之后的内容，正常译文不受影响。
QString stripExampleLabels(QString text)
{
    static const QStringList labels{QStringLiteral("输出："), QStringLiteral("输出:")};
    for (const QString &label : labels) {
        const int index = text.lastIndexOf(label);
        if (index >= 0) {
            const QString tail = text.mid(index + label.size()).trimmed();
            if (!tail.isEmpty())
                text = tail;
        }
    }
    return text;
}

} // namespace

Translator::Translator(QObject *parent)
    : QObject(parent)
    , m_manager(new QNetworkAccessManager(this))
{
}

bool Translator::looksChinese(const QString &text)
{
    static const QRegularExpression cjk(
        QStringLiteral("[\\x{3400}-\\x{4DBF}\\x{4E00}-\\x{9FFF}\\x{F900}-\\x{FAFF}]"));
    return cjk.match(text).hasMatch();
}

int Translator::translate(const QString &text, const AppConfig &cfg)
{
    const QString key = cfg.effectiveApiKey();
    if (key.isEmpty()) {
        // 没有配置 DeepSeek Key：退回免费的 MyMemory 翻译，保证开箱即用。
        return translateWithFreeService(text);
    }

    const int requestId = ++m_sequence;

    QString url = cfg.baseUrl.trimmed();
    if (url.isEmpty())
        url = QStringLiteral("https://api.deepseek.com");
    while (url.endsWith(QLatin1Char('/')))
        url.chop(1);
    if (!url.endsWith(QStringLiteral("/chat/completions")))
        url += QStringLiteral("/chat/completions");

    const QString model = cfg.model.trimmed().isEmpty() ? QStringLiteral("deepseek-flash") : cfg.model.trimmed();

    const QJsonObject systemMessage{{QStringLiteral("role"), QStringLiteral("system")},
                                    {QStringLiteral("content"), cfg.effectiveSystemPrompt()}};
    const QJsonObject userMessage{{QStringLiteral("role"), QStringLiteral("user")},
                                  {QStringLiteral("content"), text}};
    // 思考强度可配置：翻译属于"查表 + 改写"，实测 disabled/low/high 译文一致，
    // 默认 low。不管哪档都只取返回的 content（最终译文），reasoning_content 不展示。
    // 注意：思考模式下 temperature 不生效，所以不传。
    QJsonObject payload{
        {QStringLiteral("model"), model},
        {QStringLiteral("messages"), QJsonArray{systemMessage, userMessage}},
        {QStringLiteral("stream"), false}};
    const QString effort = cfg.thinkingEffort.trimmed().toLower();
    if (effort == QLatin1String("disabled")) {
        payload.insert(QStringLiteral("thinking"),
                       QJsonObject{{QStringLiteral("type"), QStringLiteral("disabled")}});
    } else {
        payload.insert(QStringLiteral("thinking"),
                       QJsonObject{{QStringLiteral("type"), QStringLiteral("enabled")}});
        payload.insert(QStringLiteral("reasoning_effort"),
                       effort.isEmpty() ? QStringLiteral("low") : effort);
    }

    QNetworkRequest request{QUrl(url)};
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("Authorization", "Bearer " + key.toUtf8());
    request.setRawHeader("Accept", "application/json");
    request.setTransferTimeout(45000);

    QNetworkReply *reply = m_manager->post(request, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, requestId] {
        reply->deleteLater();
        const QByteArray body = reply->readAll();
        const QJsonObject root = QJsonDocument::fromJson(body).object();

        if (reply->error() != QNetworkReply::NoError) {
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            QString detail = root.value(QStringLiteral("error")).toObject()
                                 .value(QStringLiteral("message")).toString();
            if (detail.isEmpty())
                detail = QString::fromUtf8(body).trimmed().left(200);
            if (status == 0) {
                // 没有 HTTP 状态码：连接失败 / 超时 / DNS 错误。
                emit finished(requestId, QString(),
                              QStringLiteral("网络请求失败：") + reply->errorString().left(120));
                return;
            }
            emit finished(requestId, QString(), friendlyHttpError(status, detail));
            return;
        }

        const QJsonArray choices = root.value(QStringLiteral("choices")).toArray();
        if (choices.isEmpty()) {
            emit finished(requestId, QString(), QStringLiteral("接口返回格式异常"));
            return;
        }
        const QString content = tidyTranslation(stripExampleLabels(
            choices.first().toObject()
                .value(QStringLiteral("message")).toObject()
                .value(QStringLiteral("content")).toString()));
        if (content.isEmpty()) {
            emit finished(requestId, QString(), QStringLiteral("接口没有返回译文"));
            return;
        }
        emit finished(requestId, content, QString());
    });

    return requestId;
}

// 没有 DeepSeek Key 时走的免费通道：MyMemory 免费翻译 API。
//
// 为什么不是 Google / Bing：
//   - translate.googleapis.com 在大陆网络直连不可达；
//   - Bing 的网页翻译接口（ttranslatev3）对非浏览器请求返回挑战页，无法稳定调用；
//     Bing 官方 Cognitive Services 需要 Azure 订阅 Key。
// MyMemory 无需 Key、国内可直连，单次请求上限 500 字节，这里按 480 字符截断。
int Translator::translateWithFreeService(const QString &text)
{
    const int requestId = ++m_sequence;
    const bool chinese = looksChinese(text);
    const QString langPair = chinese ? QStringLiteral("zh-CN|en") : QStringLiteral("en|zh-CN");
    const QString url = QStringLiteral("https://api.mymemory.translated.net/get?q=%1&langpair=%2")
                            .arg(QString::fromUtf8(QUrl::toPercentEncoding(text.left(480))),
                                 QString::fromUtf8(QUrl::toPercentEncoding(langPair)));

    QNetworkRequest request{QUrl(url)};
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("Mozilla/5.0 (Windows NT 10.0; Win64; x64)"));
    request.setTransferTimeout(15000);

    QNetworkReply *reply = m_manager->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, requestId] {
        reply->deleteLater();

        if (reply->error() != QNetworkReply::NoError) {
            emit finished(requestId, QString(),
                          QStringLiteral("没有配置 API Key，免费翻译服务也连不上：")
                              + reply->errorString().left(80));
            return;
        }

        const QJsonObject root = QJsonDocument::fromJson(reply->readAll()).object();
        const int status = root.value(QStringLiteral("responseStatus")).toInt();
        if (status != 200) {
            QString detail = root.value(QStringLiteral("responseDetails")).toString();
            if (detail.isEmpty())
                detail = QStringLiteral("状态码 %1").arg(status);
            emit finished(requestId, QString(),
                          QStringLiteral("免费翻译服务返回错误：") + detail.left(120));
            return;
        }

        QString result = tidyTranslation(root.value(QStringLiteral("responseData")).toObject()
                                             .value(QStringLiteral("translatedText")).toString());
        if (result.isEmpty()) {
            emit finished(requestId, QString(), QStringLiteral("免费翻译服务没有返回译文"));
            return;
        }
        emit finished(requestId, result, QString());
    });

    return requestId;
}
