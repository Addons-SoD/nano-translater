#include "translator.h"

#include "appconfig.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QTimer>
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
    const int requestId = ++m_sequence;
    const QString key = cfg.effectiveApiKey();
    if (key.isEmpty()) {
        const QString error = QStringLiteral("还没有配置 API Key —— 右键小蓝点 →「设置 API Key」");
        QTimer::singleShot(0, this, [this, requestId, error] { emit finished(requestId, QString(), error); });
        return requestId;
    }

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
    // deepseek-flash 默认开启思考模式、effort 为 high；这里显式声明，并且只取返回的
    // content（最终译文），reasoning_content（思维链）不展示、不入库。
    // 注意：思考模式下 temperature 不生效，所以不传。
    const QJsonObject payload{
        {QStringLiteral("model"), model},
        {QStringLiteral("messages"), QJsonArray{systemMessage, userMessage}},
        {QStringLiteral("reasoning_effort"), QStringLiteral("high")},
        {QStringLiteral("thinking"), QJsonObject{{QStringLiteral("type"), QStringLiteral("enabled")}}},
        {QStringLiteral("stream"), false}};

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
        const QString content = tidyTranslation(choices.first().toObject()
                                                    .value(QStringLiteral("message")).toObject()
                                                    .value(QStringLiteral("content")).toString());
        if (content.isEmpty()) {
            emit finished(requestId, QString(), QStringLiteral("接口没有返回译文"));
            return;
        }
        emit finished(requestId, content, QString());
    });

    return requestId;
}
