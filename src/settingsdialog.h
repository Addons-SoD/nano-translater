#pragma once

#include <QDialog>

#include "appconfig.h"

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QComboBox;
class Translator;

// API Key / 接口地址 / 模型 / 思考强度 / 系统提示词 的设置对话框，附带一次连通性测试。
class SettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(const AppConfig &cfg, QWidget *parent = nullptr);

    QString apiKey() const;
    QString baseUrl() const;
    QString model() const;
    // "disabled" / "low" / "high"
    QString thinkingEffort() const;
    // 与默认提示词一致时返回空串，表示“跟随默认值”。
    QString systemPrompt() const;

protected:
    void accept() override;

private:
    AppConfig formConfig() const;
    void testConnection();
    void onProbeFinished(int requestId, const QString &text, const QString &error);
    void resetPrompt();

    QLineEdit *m_keyEdit = nullptr;
    QLineEdit *m_baseEdit = nullptr;
    QLineEdit *m_modelEdit = nullptr;
    QComboBox *m_effortCombo = nullptr;
    QPlainTextEdit *m_promptEdit = nullptr;
    QPushButton *m_testButton = nullptr;
    QLabel *m_statusLabel = nullptr;
    Translator *m_probe = nullptr;
    int m_probeId = 0;
};
