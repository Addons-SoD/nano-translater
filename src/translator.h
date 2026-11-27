#pragma once

#include <QNetworkAccessManager>
#include <QObject>
#include <QString>

struct AppConfig;

// DeepSeek Chat Completions 的最小封装。
// 每次调用返回一个自增 requestId，结果通过 finished 信号异步送回。
class Translator : public QObject
{
    Q_OBJECT

public:
    explicit Translator(QObject *parent = nullptr);

    int translate(const QString &text, const AppConfig &cfg);

    // 文本里是否含中日韩汉字，用来决定翻译方向。
    static bool looksChinese(const QString &text);

signals:
    void finished(int requestId, const QString &translation, const QString &error);

private:
    // 没有配置 API Key 时的免费兜底（MyMemory，无需 Key）。
    int translateWithFreeService(const QString &text);

    QNetworkAccessManager *m_manager;
    int m_sequence = 0;
};
