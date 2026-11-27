#include "aboutdialog.h"

#include "appicon.h"
#include "version.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

const char *kAboutStyle = R"(
QDialog { background-color: #16233a; }
QLabel { background: transparent; }
QLabel#title { color: #ffffff; font-size: 22px; font-weight: bold; }
QLabel#version { color: #7fb4ff; font-size: 14px; }
QLabel#desc { color: #dbe7f8; font-size: 13px; }
QLabel#hint { color: #7f93b0; font-size: 11px; }
QPushButton {
    background-color: #2f6fed;
    border: none;
    border-radius: 8px;
    color: #ffffff;
    padding: 8px 26px;
    font-size: 13px;
}
QPushButton:hover { background-color: #4281ff; }
)";

} // namespace

AboutDialog::AboutDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowFlags(Qt::Dialog | Qt::WindowTitleHint | Qt::WindowCloseButtonHint
                   | Qt::WindowStaysOnTopHint);
    setWindowTitle(QStringLiteral("关于 NanoTranslator"));
    setStyleSheet(QString::fromLatin1(kAboutStyle));
    setFixedWidth(420);
    setModal(true);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(30, 26, 30, 20);
    layout->setSpacing(8);

    auto *iconLabel = new QLabel(this);
    iconLabel->setPixmap(nanoAppIcon().pixmap(72, 72));
    iconLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(iconLabel);

    auto *title = new QLabel(QStringLiteral("NanoTranslator"), this);
    title->setObjectName(QStringLiteral("title"));
    title->setAlignment(Qt::AlignCenter);
    layout->addWidget(title);

    auto *version = new QLabel(QStringLiteral("版本 %1").arg(QString::fromLatin1(NANO_TRANSLATOR_VERSION)), this);
    version->setObjectName(QStringLiteral("version"));
    version->setAlignment(Qt::AlignCenter);
    layout->addWidget(version);

    layout->addSpacing(6);

    auto *desc = new QLabel(QStringLiteral("《魔兽世界》玩家聊天翻译浮标\n半透明蓝色小圆点，点开即译"), this);
    desc->setObjectName(QStringLiteral("desc"));
    desc->setAlignment(Qt::AlignCenter);
    desc->setWordWrap(true);
    layout->addWidget(desc);

    layout->addSpacing(4);

    auto *tech = new QLabel(QStringLiteral("DeepSeek deepseek-flash · 思考强度可配置（默认低）\n"
                                           "Qt 6 静态编译 · 单文件运行"),
                            this);
    tech->setObjectName(QStringLiteral("hint"));
    tech->setAlignment(Qt::AlignCenter);
    tech->setWordWrap(true);
    layout->addWidget(tech);

    auto *link = new QLabel(QStringLiteral("<a href=\"https://github.com/Addons-SoD/nano-translater\" "
                                           "style=\"color:#7fb4ff; text-decoration:none;\">"
                                           "github.com/Addons-SoD/nano-translater</a>"),
                            this);
    link->setTextFormat(Qt::RichText);
    link->setOpenExternalLinks(true);
    link->setAlignment(Qt::AlignCenter);
    layout->addWidget(link);

    layout->addSpacing(10);

    auto *closeButton = new QPushButton(QStringLiteral("关闭"), this);
    closeButton->setDefault(true);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);

    auto *buttonRow = new QHBoxLayout;
    buttonRow->addStretch(1);
    buttonRow->addWidget(closeButton);
    buttonRow->addStretch(1);
    layout->addLayout(buttonRow);
}
