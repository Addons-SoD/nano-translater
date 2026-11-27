#include "settingsdialog.h"

#include "translator.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

const char *kDialogStyle = R"(
QDialog { background-color: #16233a; }
QLabel { color: #cbd9ee; background: transparent; }
QLabel#title { color: #ffffff; font-size: 16px; font-weight: bold; }
QLabel#hint { color: #7f93b0; font-size: 11px; }
QLabel#status { color: #9ecbff; font-size: 12px; }
QLabel#section { color: #dbe7f8; font-size: 13px; }
QLineEdit {
    background-color: #0e1729;
    border: 1px solid #2b3d5c;
    border-radius: 8px;
    color: #eef4ff;
    padding: 7px 9px;
    font-size: 13px;
    selection-background-color: #2f6fed;
}
QLineEdit:focus { border: 1px solid #4a8dff; }
QPlainTextEdit {
    background-color: #0e1729;
    border: 1px solid #2b3d5c;
    border-radius: 8px;
    color: #dce8fa;
    padding: 6px 8px;
    font-size: 12px;
    selection-background-color: #2f6fed;
}
QPlainTextEdit:focus { border: 1px solid #4a8dff; }
QComboBox {
    background-color: #0e1729;
    border: 1px solid #2b3d5c;
    border-radius: 8px;
    color: #eef4ff;
    padding: 6px 9px;
    font-size: 13px;
}
QComboBox:focus { border: 1px solid #4a8dff; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox QAbstractItemView {
    background-color: #16233a;
    border: 1px solid #2b3d5c;
    color: #e8f0fe;
    selection-background-color: #2f6fed;
    outline: none;
}
QPushButton {
    background-color: #24354f;
    border: none;
    border-radius: 8px;
    color: #e6eefc;
    padding: 8px 18px;
    font-size: 13px;
}
QPushButton:hover { background-color: #2f4566; }
QPushButton:disabled { color: #7d8ba3; }
QPushButton#primary { background-color: #2f6fed; }
QPushButton#primary:hover { background-color: #4281ff; }
QPushButton#small {
    padding: 3px 12px;
    font-size: 12px;
    background-color: #1d2c44;
    border: 1px solid #2b3d5c;
}
QPushButton#small:hover { background-color: #2a3d5c; }
QCheckBox { color: #cbd9ee; font-size: 12px; }
QScrollBar:vertical { width: 8px; background: transparent; margin: 2px; }
QScrollBar::handle:vertical { background: #2f4566; border-radius: 4px; min-height: 20px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
)";

} // namespace

SettingsDialog::SettingsDialog(const AppConfig &cfg, QWidget *parent)
    : QDialog(parent)
{
    setWindowFlags(Qt::Dialog | Qt::WindowTitleHint | Qt::WindowCloseButtonHint
                   | Qt::WindowStaysOnTopHint);
    setWindowTitle(QStringLiteral("NanoTranslator 设置"));
    setStyleSheet(QString::fromLatin1(kDialogStyle));
    setMinimumWidth(520);
    setModal(true);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(22, 20, 22, 18);
    layout->setSpacing(10);

    auto *title = new QLabel(QStringLiteral("DeepSeek 翻译设置"), this);
    title->setObjectName(QStringLiteral("title"));
    layout->addWidget(title);

    auto *hint = new QLabel(QStringLiteral("配置只保存在本机：%1\n不填 API Key 时自动使用免费的 MyMemory 翻译（无需 Key，适合短句）。")
                                .arg(AppConfig::filePath()),
                            this);
    hint->setObjectName(QStringLiteral("hint"));
    hint->setWordWrap(true);
    hint->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(hint);

    auto *form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(10);

    auto *keyRow = new QHBoxLayout;
    keyRow->setSpacing(8);
    m_keyEdit = new QLineEdit(cfg.apiKey, this);
    m_keyEdit->setEchoMode(QLineEdit::Password);
    m_keyEdit->setPlaceholderText(QStringLiteral("sk-…（也可用环境变量 DEEPSEEK_API_KEY）"));
    auto *showKey = new QCheckBox(QStringLiteral("显示"), this);
    connect(showKey, &QCheckBox::toggled, this, [this](bool on) {
        m_keyEdit->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
    });
    keyRow->addWidget(m_keyEdit, 1);
    keyRow->addWidget(showKey, 0);
    form->addRow(QStringLiteral("API Key"), keyRow);

    m_baseEdit = new QLineEdit(cfg.baseUrl, this);
    m_baseEdit->setPlaceholderText(QStringLiteral("https://api.deepseek.com"));
    form->addRow(QStringLiteral("接口地址"), m_baseEdit);

    m_modelEdit = new QLineEdit(cfg.model, this);
    m_modelEdit->setPlaceholderText(QStringLiteral("deepseek-flash"));
    m_modelEdit->setToolTip(QStringLiteral("默认 deepseek-flash，只取最终译文"));
    form->addRow(QStringLiteral("模型"), m_modelEdit);

    m_effortCombo = new QComboBox(this);
    m_effortCombo->addItem(QStringLiteral("关闭 —— 最快，不产生思考"), QStringLiteral("disabled"));
    m_effortCombo->addItem(QStringLiteral("低 —— 推荐（默认）"), QStringLiteral("low"));
    m_effortCombo->addItem(QStringLiteral("高 —— 思考更久"), QStringLiteral("high"));
    {
        const int idx = m_effortCombo->findData(cfg.thinkingEffort);
        m_effortCombo->setCurrentIndex(idx >= 0 ? idx : 1);
    }
    m_effortCombo->setToolTip(QStringLiteral("翻译属于查表改写，实测三档译文一致，低档更省时间"));
    form->addRow(QStringLiteral("思考强度"), m_effortCombo);

    layout->addLayout(form);

    auto *promptHeader = new QHBoxLayout;
    promptHeader->setContentsMargins(0, 6, 0, 0);
    promptHeader->setSpacing(8);
    auto *promptLabel = new QLabel(QStringLiteral("系统提示词"), this);
    promptLabel->setObjectName(QStringLiteral("section"));
    auto *resetButton = new QPushButton(QStringLiteral("恢复默认"), this);
    resetButton->setObjectName(QStringLiteral("small"));
    resetButton->setCursor(Qt::PointingHandCursor);
    resetButton->setToolTip(QStringLiteral("恢复《魔兽世界》聊天翻译的默认提示词"));
    connect(resetButton, &QPushButton::clicked, this, &SettingsDialog::resetPrompt);
    promptHeader->addWidget(promptLabel, 0);
    promptHeader->addStretch(1);
    promptHeader->addWidget(resetButton, 0);
    layout->addLayout(promptHeader);

    m_promptEdit = new QPlainTextEdit(cfg.effectiveSystemPrompt(), this);
    m_promptEdit->setFont(QFont(QStringLiteral("Consolas"), 9));
    m_promptEdit->setFixedHeight(150);
    m_promptEdit->setTabChangesFocus(true);
    layout->addWidget(m_promptEdit);

    m_statusLabel = new QLabel(QString(), this);
    m_statusLabel->setObjectName(QStringLiteral("status"));
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setMinimumHeight(18);
    layout->addWidget(m_statusLabel);

    auto *buttons = new QHBoxLayout;
    buttons->setSpacing(10);
    m_testButton = new QPushButton(QStringLiteral("测试连接"), this);
    connect(m_testButton, &QPushButton::clicked, this, &SettingsDialog::testConnection);
    buttons->addWidget(m_testButton);
    buttons->addStretch(1);

    auto *cancelButton = new QPushButton(QStringLiteral("取消"), this);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    buttons->addWidget(cancelButton);

    auto *saveButton = new QPushButton(QStringLiteral("保存"), this);
    saveButton->setObjectName(QStringLiteral("primary"));
    saveButton->setDefault(true);
    connect(saveButton, &QPushButton::clicked, this, &SettingsDialog::accept);
    buttons->addWidget(saveButton);

    layout->addLayout(buttons);

    m_probe = new Translator(this);
    connect(m_probe, &Translator::finished, this, &SettingsDialog::onProbeFinished);

    m_keyEdit->setFocus();
    m_keyEdit->selectAll();
}

QString SettingsDialog::apiKey() const
{
    return m_keyEdit->text().trimmed();
}

QString SettingsDialog::baseUrl() const
{
    const QString text = m_baseEdit->text().trimmed();
    return text.isEmpty() ? QStringLiteral("https://api.deepseek.com") : text;
}

QString SettingsDialog::model() const
{
    const QString text = m_modelEdit->text().trimmed();
    return text.isEmpty() ? QStringLiteral("deepseek-flash") : text;
}

QString SettingsDialog::thinkingEffort() const
{
    const QString effort = m_effortCombo ? m_effortCombo->currentData().toString() : QString();
    return effort.isEmpty() ? QStringLiteral("low") : effort;
}

QString SettingsDialog::systemPrompt() const
{
    const QString text = m_promptEdit->toPlainText().trimmed();
    if (text.isEmpty() || text == defaultSystemPrompt().trimmed())
        return QString(); // 跟随默认值
    return text;
}

AppConfig SettingsDialog::formConfig() const
{
    AppConfig cfg;
    cfg.apiKey = apiKey();
    cfg.baseUrl = baseUrl();
    cfg.model = model();
    cfg.thinkingEffort = thinkingEffort();
    cfg.systemPrompt = systemPrompt();
    return cfg;
}

void SettingsDialog::resetPrompt()
{
    m_promptEdit->setPlainText(defaultSystemPrompt());
    m_statusLabel->setStyleSheet(QStringLiteral("color: #9ecbff; font-size: 12px;"));
    m_statusLabel->setText(QStringLiteral("已恢复默认提示词，保存后生效。"));
}

void SettingsDialog::testConnection()
{
    if (m_testButton->isEnabled() == false)
        return;

    m_probeId = 0;
    m_testButton->setEnabled(false);
    m_testButton->setText(QStringLiteral("测试中…"));
    m_statusLabel->setStyleSheet(QStringLiteral("color: #9ecbff; font-size: 12px;"));
    m_statusLabel->setText(QStringLiteral("正在请求 DeepSeek…"));

    m_probeId = m_probe->translate(QStringLiteral("lf1m dps, wts [秘银锭] ×20"), formConfig());
}

void SettingsDialog::onProbeFinished(int requestId, const QString &text, const QString &error)
{
    if (m_probeId != 0 && requestId != m_probeId)
        return;

    m_testButton->setEnabled(true);
    m_testButton->setText(QStringLiteral("测试连接"));

    if (!error.isEmpty()) {
        m_statusLabel->setStyleSheet(QStringLiteral("color: #ffb4b4; font-size: 12px;"));
        m_statusLabel->setText(error);
        return;
    }
    m_statusLabel->setStyleSheet(QStringLiteral("color: #8ef0c0; font-size: 12px;"));
    m_statusLabel->setText(QStringLiteral("连接正常，示例译文：%1").arg(text));
}

void SettingsDialog::accept()
{
    if (apiKey().isEmpty() && qEnvironmentVariable("DEEPSEEK_API_KEY").trimmed().isEmpty()) {
        m_statusLabel->setStyleSheet(QStringLiteral("color: #ffcf8f; font-size: 12px;"));
        m_statusLabel->setText(QStringLiteral("没有填写 API Key，翻译时会提示配置。"));
    }
    QDialog::accept();
}
