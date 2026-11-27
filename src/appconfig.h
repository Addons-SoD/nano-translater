#pragma once

#include <QPoint>
#include <QString>

// 《魔兽世界》玩家聊天翻译的默认系统提示词。
QString defaultSystemPrompt();

// 应用配置：API Key / 接口地址 / 模型 / 思考强度 / 系统提示词 / 窗口状态。
// 全部保存在 %APPDATA%\NanoTranslator\config.ini，纯本地，不上传。
struct AppConfig
{
    QString apiKey;
    QString baseUrl = QStringLiteral("https://api.deepseek.com");
    QString model = QStringLiteral("deepseek-flash");
    QString systemPrompt; // 为空时使用默认提示词
    // 思考强度："disabled" / "low" / "high"。翻译是查表改写类任务，
    // 实测三档译文一致，默认用 low 兼顾速度和偶发的复杂表达。
    QString thinkingEffort = QStringLiteral("low");
    bool pinned = true;
    bool autoTranslate = true;
    QPoint dotPos{-1, -1};

    // 优先使用配置里的 Key，其次回退到环境变量 DEEPSEEK_API_KEY。
    QString effectiveApiKey() const;
    // 配置里没写提示词时回退到 defaultSystemPrompt()。
    QString effectiveSystemPrompt() const;

    static QString filePath();
    static AppConfig load();
    void save() const;
};
