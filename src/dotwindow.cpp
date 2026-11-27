#include "dotwindow.h"

#include "aboutdialog.h"
#include "appicon.h"
#include "settingsdialog.h"
#include "translator.h"
#include "version.h"

#include <QAbstractAnimation>
#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QCursor>
#include <QFont>
#include <QFrame>
#include <QIcon>
#include <QPixmap>
#include <QSystemTrayIcon>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QScreen>
#include <QScrollBar>
#include <QTextCursor>
#include <QTextDocument>
#include <QVBoxLayout>

#include <cmath>

namespace {

constexpr int kDotSize = 64;         // 收起时的圆直径
constexpr int kPanelWidth = 384;     // 展开后的面板宽度
constexpr int kPadding = 16;         // 面板左右/底部内边距
constexpr int kTopPadding = 14;
constexpr int kHeadHeight = 18;      // 顶部方向标签行高
constexpr int kCornerRadius = 18;
constexpr int kMinInputHeight = 34;
constexpr int kMaxInputHeight = 150;
constexpr int kMinOutputHeight = 26;
constexpr int kMaxOutputHeight = 320;
constexpr int kScrollBarReserve = 6; // 竖直滚动条预留宽度
constexpr int kDividerHeight = 1;    // 输入框与译文之间的白色分隔线
constexpr int kIdleBaseMs = 5000;      // 刚展开 / 没有译文时的收起时间
constexpr int kIdleReadMsPerChar = 160; // 每多一个字多给 160 毫秒阅读时间
constexpr int kIdleMaxMs = 30000;       // 长译文最多停留 30 秒
constexpr int kCopyButtonSize = 20;

const char *kInputStyle = R"(
QTextEdit {
    background: transparent;
    border: none;
    color: #ffffff;
    selection-background-color: rgba(120, 190, 255, 120);
    selection-color: #ffffff;
}
QScrollBar:vertical {
    width: 5px; background: transparent; margin: 0;
}
QScrollBar::handle:vertical {
    background: rgba(255, 255, 255, 70); border-radius: 2px; min-height: 16px;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
)";

const char *kOutputStyle = R"(
QTextEdit {
    background: transparent;
    border: none;
    color: #e9f2ff;
    selection-background-color: rgba(120, 190, 255, 120);
    selection-color: #ffffff;
}
QScrollBar:vertical {
    width: 5px; background: transparent; margin: 0;
}
QScrollBar::handle:vertical {
    background: rgba(255, 255, 255, 70); border-radius: 2px; min-height: 16px;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
)";

const char *kMenuStyle = R"(
QMenu {
    background-color: #16233a;
    border: 1px solid #2c3f5e;
    border-radius: 10px;
    padding: 6px;
    color: #e8f0fe;
}
QMenu::item { padding: 7px 26px 7px 14px; border-radius: 6px; }
QMenu::item:selected { background-color: #2f6fed; }
QMenu::separator { height: 1px; background: #2c3f5e; margin: 5px 8px; }
QMenu::indicator { width: 14px; height: 14px; }
)";

QFont uiFont(int pixelSize, bool bold = false)
{
    QFont font;
    font.setFamilies({QStringLiteral("Microsoft YaHei UI"),
                      QStringLiteral("Microsoft YaHei"),
                      QStringLiteral("Segoe UI")});
    font.setPixelSize(pixelSize);
    font.setBold(bold);
    return font;
}

int documentHeight(QTextEdit *edit, int width, int minHeight, int maxHeight)
{
    QTextDocument *doc = edit->document();
    doc->setTextWidth(width);
    const int height = static_cast<int>(std::ceil(doc->size().height())) + 6;
    return qBound(minHeight, height, maxHeight);
}

QMenu *makeMenu(QWidget *parent)
{
    auto *menu = new QMenu(parent);
    menu->setStyleSheet(QString::fromLatin1(kMenuStyle));
    menu->setAttribute(Qt::WA_TranslucentBackground);
    menu->setWindowFlags(menu->windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    return menu;
}

} // namespace

ClickLabel::ClickLabel(const QString &text, QWidget *parent)
    : QLabel(text, parent)
{
}

void ClickLabel::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        event->accept();
        return;
    }
    QLabel::mousePressEvent(event);
}

void ClickLabel::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint())) {
        emit clicked();
        event->accept();
        return;
    }
    QLabel::mouseReleaseEvent(event);
}

CopyButton::CopyButton(QWidget *parent)
    : QAbstractButton(parent)
{
    setFixedSize(kCopyButtonSize, kCopyButtonSize);
    setCursor(Qt::PointingHandCursor);
    setToolTip(QStringLiteral("复制译文"));
    setFocusPolicy(Qt::NoFocus);
    m_resetTimer.setSingleShot(true);
    m_resetTimer.setInterval(1200);
    connect(&m_resetTimer, &QTimer::timeout, this, [this] {
        m_copied = false;
        update();
    });
}

void CopyButton::flashCopied()
{
    m_copied = true;
    m_resetTimer.start();
    update();
}

void CopyButton::enterEvent(QEnterEvent *event)
{
    m_hover = true;
    update();
    QAbstractButton::enterEvent(event);
}

void CopyButton::leaveEvent(QEvent *event)
{
    m_hover = false;
    update();
    QAbstractButton::leaveEvent(event);
}

void CopyButton::paintEvent(QPaintEvent *){
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF circle = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QColor fill;
    if (m_copied)
        fill = QColor(112, 236, 178, 215);
    else if (m_hover)
        fill = QColor(255, 255, 255, 96);
    else
        fill = QColor(255, 255, 255, 38);

    painter.setPen(QPen(QColor(255, 255, 255, m_copied ? 150 : 72), 1.0));
    painter.setBrush(fill);
    painter.drawEllipse(circle);

    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 255, 255, m_copied ? 240 : 205), 1.35,
                        Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));

    const qreal w = width();
    const qreal h = height();
    if (m_copied) {
        QPainterPath check;
        check.moveTo(w * 0.30, h * 0.52);
        check.lineTo(w * 0.44, h * 0.67);
        check.lineTo(w * 0.72, h * 0.35);
        painter.drawPath(check);
    } else {
        // 两个叠起来的小圆角矩形 = 复制图标
        painter.drawRoundedRect(QRectF(w * 0.28, h * 0.28, w * 0.30, h * 0.30), 1.4, 1.4);
        painter.drawRoundedRect(QRectF(w * 0.40, h * 0.42, w * 0.30, h * 0.30), 1.4, 1.4);
    }
}

void InputEdit::keyPressEvent(QKeyEvent *event)
{
    const bool isEnter = event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter;
    if (isEnter && !(event->modifiers() & Qt::ShiftModifier)) {
        emit submitted();
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_Escape) {
        emit dismissed();
        event->accept();
        return;
    }
    QTextEdit::keyPressEvent(event);
}

DotWindow::DotWindow(const AppConfig &cfg, QWidget *parent)
    : QWidget(parent)
    , m_cfg(cfg)
{
    setWindowFlags(Qt::FramelessWindowHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground);
    setWindowTitle(QStringLiteral("NanoTranslator"));
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);

    m_translator = new Translator(this);
    connect(m_translator, &Translator::finished, this, &DotWindow::onTranslated);

    m_debounce.setSingleShot(true);
    m_debounce.setInterval(1100);
    connect(&m_debounce, &QTimer::timeout, this, [this] {
        if (m_cfg.autoTranslate)
            requestTranslate();
    });

    // 展开后一段时间没有任何输入/点击/滚动，就自动收成圆点。
    // 时长和译文长度挂钩（见 idleTimeoutMs），翻译请求还在进行时不收起。
    m_idleTimer.setSingleShot(true);
    m_idleTimer.setInterval(kIdleBaseMs);
    connect(&m_idleTimer, &QTimer::timeout, this, [this] {
        if (!m_expanded)
            return;
        if (m_pendingId != 0) {
            m_idleTimer.start();
            return;
        }
        collapse();
    });

    buildUi();
    applyPinned(m_cfg.pinned);

    const QRect available = availableGeometry();
    if (m_cfg.dotPos.x() >= 0 && m_cfg.dotPos.y() >= 0)
        m_dotPos = m_cfg.dotPos;
    else
        m_dotPos = QPoint(available.right() - kDotSize - 32, available.center().y());

    resize(kDotSize, kDotSize);
    move(clampOrigin(m_dotPos, QSize(kDotSize, kDotSize)));
    updateMask();

    setupTray();
}

DotWindow::~DotWindow()
{
    if (m_tray)
        m_tray->hide();
}

void DotWindow::setupTray()
{
    if (m_tray || !QSystemTrayIcon::isSystemTrayAvailable())
        return;

    m_tray = new QSystemTrayIcon(nanoAppIcon(), this);
    m_tray->setToolTip(QStringLiteral("NanoTranslator · 魔兽聊天翻译"));

    auto *trayMenu = makeMenu(this);

    auto *toggleAction = trayMenu->addAction(QStringLiteral("展开输入框"));
    connect(toggleAction, &QAction::triggered, this, [this] {
        show();
        raise();
        activateWindow();
        toggleExpanded();
        restartIdle();
    });
    connect(trayMenu, &QMenu::aboutToShow, this, [this, toggleAction] {
        toggleAction->setText(m_expanded ? QStringLiteral("收起面板")
                                         : QStringLiteral("展开输入框"));
    });

    trayMenu->addSeparator();
    auto *settingsAction = trayMenu->addAction(QStringLiteral("设置…"));
    connect(settingsAction, &QAction::triggered, this, [this] {
        show();
        raise();
        openSettings();
    });

    auto *aboutAction = trayMenu->addAction(QStringLiteral("关于 NanoTranslator…"));
    connect(aboutAction, &QAction::triggered, this, &DotWindow::showAbout);

    trayMenu->addSeparator();
    auto *quitAction = trayMenu->addAction(QStringLiteral("退出"));
    connect(quitAction, &QAction::triggered, qApp, &QApplication::quit);

    m_tray->setContextMenu(trayMenu);

    connect(m_tray, &QSystemTrayIcon::activated, this,
            [this](QSystemTrayIcon::ActivationReason reason) {
                if (reason != QSystemTrayIcon::Trigger && reason != QSystemTrayIcon::DoubleClick)
                    return;
                bringToFront();
            });

    m_tray->show();
}

void DotWindow::buildUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->setSizeConstraint(QLayout::SetNoConstraint);

    m_content = new QWidget(this);
    m_content->setAttribute(Qt::WA_TranslucentBackground);
    root->addWidget(m_content);

    m_contentLayout = new QVBoxLayout(m_content);
    m_contentLayout->setContentsMargins(kPadding, kTopPadding, kPadding, kPadding);
    m_contentLayout->setSpacing(6);

    auto *headRow = new QHBoxLayout;
    headRow->setContentsMargins(0, 0, 0, 0);
    headRow->setSpacing(8);

    m_directionLabel = new QLabel(m_content);
    m_directionLabel->setFont(uiFont(11));
    m_directionLabel->setFixedHeight(kHeadHeight);
    m_directionLabel->setTextFormat(Qt::PlainText);

    m_closeLabel = new ClickLabel(QStringLiteral("✕"), m_content);
    m_closeLabel->setFont(uiFont(13));
    m_closeLabel->setAlignment(Qt::AlignCenter);
    m_closeLabel->setFixedSize(18, kHeadHeight);
    m_closeLabel->setCursor(Qt::PointingHandCursor);
    m_closeLabel->setToolTip(QStringLiteral("收起（Esc）"));
    connect(m_closeLabel, &ClickLabel::clicked, this, &DotWindow::collapse);

    headRow->addWidget(m_directionLabel, 1);
    headRow->addWidget(m_closeLabel, 0);
    m_contentLayout->addLayout(headRow);

    m_input = new InputEdit(m_content);
    m_input->setAcceptRichText(false);
    m_input->setFrameShape(QFrame::NoFrame);
    m_input->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_input->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_input->setFont(uiFont(15));
    m_input->setTabChangesFocus(true);
    m_input->document()->setDocumentMargin(0);
    m_input->setStyleSheet(QString::fromLatin1(kInputStyle));
    m_input->setPlaceholderText(QStringLiteral("输入中文或英文，Enter 翻译"));
    QPalette inputPalette = m_input->palette();
    inputPalette.setColor(QPalette::PlaceholderText, QColor(255, 255, 255, 110));
    inputPalette.setColor(QPalette::Text, QColor(255, 255, 255));
    m_input->setPalette(inputPalette);
    connect(m_input, &InputEdit::submitted, this, &DotWindow::requestTranslate);
    connect(m_input, &InputEdit::dismissed, this, &DotWindow::collapse);
    connect(m_input, &QTextEdit::textChanged, this, &DotWindow::onTextChanged);
    m_contentLayout->addWidget(m_input);

    // 输入框和译文之间的白色分隔线（只有出现译文时才显示）。
    m_divider = new QFrame(m_content);
    m_divider->setFixedHeight(kDividerHeight);
    m_divider->setStyleSheet(QStringLiteral("background-color: rgba(255, 255, 255, 72); border: none;"));
    m_divider->setVisible(false);
    m_contentLayout->addWidget(m_divider);

    m_output = new QTextEdit(m_content);
    m_output->setReadOnly(true);
    m_output->setFrameShape(QFrame::NoFrame);
    m_output->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_output->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_output->setFont(uiFont(15));
    m_output->document()->setDocumentMargin(0);
    m_output->setStyleSheet(QString::fromLatin1(kOutputStyle));
    m_output->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    m_output->setContextMenuPolicy(Qt::CustomContextMenu);
    m_output->setVisible(false);
    connect(m_output, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        QMenu *menu = makeMenu(this);
        QAction *copyAction = menu->addAction(QStringLiteral("复制译文"));
        connect(copyAction, &QAction::triggered, this, [this] {
            QGuiApplication::clipboard()->setText(m_output->toPlainText());
            m_copyButton->flashCopied();
        });
        menu->addSeparator();
        QAction *selectAllAction = menu->addAction(QStringLiteral("全选"));
        connect(selectAllAction, &QAction::triggered, m_output, &QTextEdit::selectAll);
        menu->exec(m_output->mapToGlobal(pos));
        menu->deleteLater();
    });
    m_contentLayout->addWidget(m_output);

    // 译文右下角的圆形「复制」按钮。挂在面板容器上（而不是 QTextEdit 内部），
    // 避免 QTextEdit 的 viewport 抢走鼠标事件；位置在 positionCopyButton() 里算。
    m_copyButton = new CopyButton(m_content);
    m_copyButton->setVisible(false);
    connect(m_copyButton, &QAbstractButton::clicked, this, &DotWindow::copyOutput);

    m_content->setVisible(false);
    updateDirection(QString());

    // 任何输入/点击/滚动/键盘操作都算“有动作”，重置 5 秒空闲收起计时。
    m_input->installEventFilter(this);
    m_input->viewport()->installEventFilter(this);
    m_input->viewport()->setMouseTracking(true);
    m_output->installEventFilter(this);
    m_output->viewport()->installEventFilter(this);
    m_output->viewport()->setMouseTracking(true);
    m_content->installEventFilter(this);
    m_content->setMouseTracking(true);
    setMouseTracking(true);
}

void DotWindow::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const QRectF bounds = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QPainterPath shape;
    if (roundShape())
        shape.addEllipse(bounds);
    else
        shape.addRoundedRect(bounds, kCornerRadius, kCornerRadius);

    QLinearGradient gradient(0, 0, 0, height());
    if (roundShape()) {
        const bool flashing = m_flash && m_flashTimer.isValid() && m_flashTimer.elapsed() < 420;
        if (flashing) {
            gradient.setColorAt(0.0, QColor(122, 240, 200, 245));
            gradient.setColorAt(1.0, QColor(28, 168, 128, 248));
        } else {
            gradient.setColorAt(0.0, QColor(108, 182, 255, m_hover ? 242 : 224));
            gradient.setColorAt(1.0, QColor(32, 102, 232, m_hover ? 246 : 230));
        }
    } else {
        gradient.setColorAt(0.0, QColor(30, 60, 116, 244));
        gradient.setColorAt(1.0, QColor(15, 33, 72, 248));
    }
    painter.fillPath(shape, QBrush(gradient));
    painter.setPen(QPen(QColor(255, 255, 255, roundShape() ? 92 : 46), 1.2));
    painter.drawPath(shape);

    if (roundShape()) {
        painter.setFont(uiFont(qRound(kDotSize * 0.42), true));
        painter.setPen(QColor(255, 255, 255, 250));
        painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("译"));
    }
}

bool DotWindow::roundShape() const
{
    return width() <= 80 && qAbs(width() - height()) <= 2;
}

void DotWindow::updateMask()
{
    QPainterPath shape;
    if (roundShape()) {
        shape.addEllipse(QRectF(rect()).adjusted(-1.0, -1.0, 1.0, 1.0));
    } else {
        shape.addRoundedRect(QRectF(rect()), kCornerRadius, kCornerRadius);
    }
    const QRegion region(shape.toFillPolygon().toPolygon());
    setMask(region);
}

void DotWindow::resizeEvent(QResizeEvent *event)
{
    updateMask();
    positionCopyButton();
    QWidget::resizeEvent(event);
}

void DotWindow::showEvent(QShowEvent *event)
{
    updateMask();
    positionCopyButton();
    QWidget::showEvent(event);
}

void DotWindow::enterEvent(QEnterEvent *event)
{
    m_hover = true;
    touchIdle();
    update();
    QWidget::enterEvent(event);
}

void DotWindow::leaveEvent(QEvent *event)
{
    m_hover = false;
    update();
    QWidget::leaveEvent(event);
}

void DotWindow::applyPinned(bool pinned)
{
    m_cfg.pinned = pinned;
    const bool wasVisible = isVisible();
    const QRect current = geometry();
    setWindowFlag(Qt::WindowStaysOnTopHint, pinned);
    if (wasVisible) {
        setGeometry(current);
        show();
    }
    m_cfg.save();
}

int DotWindow::panelWidth() const
{
    const QRect available = availableGeometry();
    return qMin(kPanelWidth, qMax(260, available.width() - 24));
}

QRect DotWindow::availableGeometry() const
{
    const QPoint center = m_dotPos + QPoint(kDotSize / 2, kDotSize / 2);
    QScreen *screen = QGuiApplication::screenAt(center);
    if (!screen)
        screen = QGuiApplication::screenAt(QCursor::pos());
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    return screen ? screen->availableGeometry() : QRect(0, 0, 1280, 800);
}

QPoint DotWindow::clampOrigin(const QPoint &origin, const QSize &size) const
{
    const QRect available = availableGeometry();
    const int maxX = qMax(available.left(), available.right() - size.width() + 1);
    const int maxY = qMax(available.top(), available.bottom() - size.height() + 1);
    return QPoint(qBound(available.left(), origin.x(), maxX),
                  qBound(available.top(), origin.y(), maxY));
}

void DotWindow::animateGeometry(const QRect &target)
{
    if (!m_animation) {
        m_animation = new QPropertyAnimation(this, "geometry", this);
        m_animation->setDuration(170);
        m_animation->setEasingCurve(QEasingCurve::OutCubic);
    }
    m_animation->stop();
    m_animation->setStartValue(geometry());
    m_animation->setEndValue(target);
    m_animation->start();
}

void DotWindow::relayout(bool animate)
{
    if (!m_expanded)
        return;

    const int width = panelWidth();
    const int inner = width - kPadding * 2;
    const int textWidth = inner - kScrollBarReserve;

    m_input->setFixedWidth(inner);
    const int inputHeight = documentHeight(m_input, textWidth, kMinInputHeight, kMaxInputHeight);
    m_input->setFixedHeight(inputHeight);

    int outputHeight = 0;
    if (m_outputVisible) {
        m_output->setFixedWidth(inner);
        outputHeight = documentHeight(m_output, textWidth, kMinOutputHeight, kMaxOutputHeight);
        m_output->setFixedHeight(outputHeight);
    }
    m_output->setVisible(m_outputVisible);
    m_divider->setVisible(m_outputVisible);
    m_copyButton->setVisible(m_outputVisible);

    const int height = kTopPadding + kHeadHeight + 6 + inputHeight
                       + (m_outputVisible ? 6 + kDividerHeight + 6 + outputHeight : 0) + kPadding;

    m_contentLayout->activate(); // 先让布局把子控件摆好，复制按钮才能对上输出区
    positionCopyButton();

    const QRect target(clampOrigin(m_dotPos, QSize(width, height)), QSize(width, height));
    if (target == m_lastTarget)
        return;
    m_lastTarget = target;

    if (animate)
        animateGeometry(target);
    else
        setGeometry(target);
}

void DotWindow::positionCopyButton()
{
    if (!m_copyButton || !m_output)
        return;

    const QRect area = m_output->geometry(); // 相对 m_content
    const int scrollBarWidth = m_output->verticalScrollBar()->isVisible()
                                   ? m_output->verticalScrollBar()->width()
                                   : 0;
    const int x = area.right() - m_copyButton->width() - 3 - scrollBarWidth;
    const int y = area.bottom() - m_copyButton->height() - 3;
    m_copyButton->move(qMax(0, x), qMax(0, y));
    m_copyButton->raise();
}

void DotWindow::copyOutput()
{
    const QString text = m_output->toPlainText().trimmed();
    if (text.isEmpty())
        return;
    QGuiApplication::clipboard()->setText(text);
    m_copyButton->flashCopied();
    restartIdle();
}

void DotWindow::touchIdle()
{
    if (m_expanded) {
        m_idleTimer.setInterval(idleTimeoutMs());
        m_idleTimer.start();
    }
}

void DotWindow::restartIdle()
{
    if (m_expanded) {
        m_idleTimer.setInterval(idleTimeoutMs());
        m_idleTimer.start();
    }
}

void DotWindow::stopIdle()
{
    m_idleTimer.stop();
}

// 自动收起的时间随译文长度变化：基础 5 秒，每多一个字加 160ms（约每秒 6 字，
// 比正常中文阅读速度稍慢一点），最长 30 秒，保证长译文能读完再收。
int DotWindow::idleTimeoutMs() const
{
    if (!m_outputVisible)
        return kIdleBaseMs;
    const int length = m_output->toPlainText().trimmed().size();
    if (length <= 0)
        return kIdleBaseMs;
    const int timeout = 4000 + length * kIdleReadMsPerChar;
    return qBound(kIdleBaseMs, timeout, kIdleMaxMs);
}

void DotWindow::expand()
{
    if (m_expanded)
        return;
    m_expanded = true;
    m_lastTarget = QRect();
    m_content->setVisible(true);
    relayout(true);
    restartIdle();
    QTimer::singleShot(200, this, [this] {
        if (m_expanded)
            m_input->setFocus(Qt::OtherFocusReason);
    });
}

void DotWindow::collapse()
{
    if (!m_expanded)
        return;
    m_expanded = false;
    stopIdle();
    m_debounce.stop();
    // 正在路上的请求直接作废，免得收起后结果又冒出来。
    m_pendingId = 0;
    m_inflightText.clear();
    m_lastTranslated.clear();

    m_lastTarget = QRect();
    m_content->setVisible(false);
    animateGeometry(QRect(clampOrigin(m_dotPos, QSize(kDotSize, kDotSize)), QSize(kDotSize, kDotSize)));
    savePosition();

    // 收起动画结束后清空输入和译文，下次展开是干净的空白面板。
    QTimer::singleShot(200, this, [this] {
        if (m_expanded)
            return; // 这期间又展开了，保留内容
        m_input->clear();
        m_outputVisible = false;
        m_output->clear();
        m_output->setVisible(false);
        m_divider->setVisible(false);
        m_copyButton->setVisible(false);
        updateDirection(QString());
        m_lastTarget = QRect();
    });
}

void DotWindow::toggleExpanded()
{
    if (m_expanded)
        collapse();
    else
        expand();
}

void DotWindow::updateDirection(const QString &text)
{
    if (text.trimmed().isEmpty()) {
        m_directionLabel->setText(QStringLiteral("中文 ⇄ English"));
        m_directionLabel->setStyleSheet(QStringLiteral("color: rgba(186, 212, 250, 150); background: transparent;"));
        return;
    }
    m_directionLabel->setText(Translator::looksChinese(text) ? QStringLiteral("中文 → English")
                                                             : QStringLiteral("English → 中文"));
    m_directionLabel->setStyleSheet(QStringLiteral("color: rgba(198, 222, 255, 205); background: transparent;"));
}

void DotWindow::onTextChanged()
{
    const QString text = m_input->toPlainText();
    updateDirection(text);
    touchIdle();

    if (text.trimmed().isEmpty()) {
        m_lastTranslated.clear();
        m_inflightText.clear();
        m_pendingId = 0;
        setOutput(QString(), OutputKind::Normal);
    } else {
        relayout(true);
    }
    m_debounce.start();
}

void DotWindow::setOutput(const QString &text, OutputKind kind)
{
    const bool visible = !text.trimmed().isEmpty();
    m_outputVisible = visible;

    if (!visible) {
        m_output->clear();
    } else if (kind == OutputKind::Error) {
        m_output->setHtml(QStringLiteral("<span style=\"color:#ffc9c9;\">%1</span>").arg(text.toHtmlEscaped()));
    } else if (kind == OutputKind::Busy) {
        m_output->setHtml(QStringLiteral("<span style=\"color:#9ecbff;\">%1</span>").arg(text.toHtmlEscaped()));
    } else {
        m_output->setPlainText(text);
    }
    m_output->verticalScrollBar()->setValue(0);

    relayout(true);
}

void DotWindow::requestTranslate()
{
    const QString text = m_input->toPlainText().trimmed();
    if (text.isEmpty())
        return;
    if (text == m_inflightText)
        return;
    if (text == m_lastTranslated && m_pendingId == 0)
        return;

    m_inflightText = text;
    setOutput(QStringLiteral("翻译中…"), OutputKind::Busy);
    m_pendingId = m_translator->translate(text, m_cfg);
    restartIdle();
}

void DotWindow::onTranslated(int requestId, const QString &text, const QString &error)
{
    if (requestId != m_pendingId)
        return;
    m_pendingId = 0;
    m_inflightText.clear();

    if (!error.isEmpty()) {
        setOutput(error, OutputKind::Error);
        touchIdle();
        return;
    }
    m_lastTranslated = m_input->toPlainText().trimmed();
    setOutput(text, OutputKind::Normal);
    // setOutput 之后 m_outputVisible 才为真，这里重启计时器才会按译文长度计算停留时间。
    touchIdle();
}

void DotWindow::openSettings()
{
    stopIdle();
    SettingsDialog dialog(m_cfg, this);
    if (dialog.exec() != QDialog::Accepted) {
        restartIdle();
        return;
    }

    m_cfg.apiKey = dialog.apiKey();
    m_cfg.baseUrl = dialog.baseUrl();
    m_cfg.model = dialog.model();
    m_cfg.thinkingEffort = dialog.thinkingEffort();
    m_cfg.systemPrompt = dialog.systemPrompt();
    m_cfg.save();
    flashSaved();
    restartIdle();
}

void DotWindow::showAbout()
{
    stopIdle();
    AboutDialog dialog(this);
    dialog.exec();
    restartIdle();
}

// 把已经运行的浮标叫到前面：托盘单击、以及第二个实例启动时都用它。
void DotWindow::bringToFront()
{
    show();
    raise();
    activateWindow();
    if (!m_expanded)
        expand();
    else
        m_input->setFocus(Qt::OtherFocusReason);
    restartIdle();
}

void DotWindow::flashSaved()
{
    m_flash = true;
    m_flashTimer.start();
    update();
    QTimer::singleShot(520, this, [this] {
        m_flash = false;
        update();
    });
}

void DotWindow::savePosition()
{
    m_cfg.dotPos = m_dotPos;
    m_cfg.save();
}

void DotWindow::mousePressEvent(QMouseEvent *event)
{
    touchIdle();
    if (event->button() == Qt::LeftButton) {
        m_pressed = true;
        m_dragged = false;
        m_pressGlobal = event->globalPosition().toPoint();
        m_pressOrigin = pos();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void DotWindow::mouseMoveEvent(QMouseEvent *event)
{
    touchIdle();
    if (!m_pressed) {
        QWidget::mouseMoveEvent(event);
        return;
    }
    const QPoint delta = event->globalPosition().toPoint() - m_pressGlobal;
    if (!m_dragged && delta.manhattanLength() > 4)
        m_dragged = true;
    if (m_dragged) {
        const QPoint next = clampOrigin(m_pressOrigin + delta, size());
        move(next);
        m_dotPos = next;
        event->accept();
    }
}

void DotWindow::mouseReleaseEvent(QMouseEvent *event)
{
    touchIdle();
    if (event->button() == Qt::LeftButton) {
        const bool dragged = m_dragged;
        m_pressed = false;
        m_dragged = false;
        if (dragged) {
            savePosition();
        } else if (!m_expanded) {
            expand();
        }
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void DotWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape && m_expanded) {
        collapse();
        return;
    }
    QWidget::keyPressEvent(event);
}

void DotWindow::contextMenuEvent(QContextMenuEvent *event)
{
    QMenu *menu = makeMenu(this);

    QAction *pinAction = menu->addAction(QStringLiteral("锁定在最顶层"));
    pinAction->setCheckable(true);
    pinAction->setChecked(m_cfg.pinned);
    connect(pinAction, &QAction::toggled, this, &DotWindow::applyPinned);

    QAction *autoAction = menu->addAction(QStringLiteral("输入停顿后自动翻译"));
    autoAction->setCheckable(true);
    autoAction->setChecked(m_cfg.autoTranslate);
    connect(autoAction, &QAction::toggled, this, [this](bool on) {
        m_cfg.autoTranslate = on;
        m_cfg.save();
    });

    menu->addSeparator();

    QAction *toggleAction = menu->addAction(m_expanded ? QStringLiteral("收起面板")
                                                       : QStringLiteral("展开输入框"));
    connect(toggleAction, &QAction::triggered, this, &DotWindow::toggleExpanded);

    QAction *apiAction = menu->addAction(QStringLiteral("设置 API Key…"));
    connect(apiAction, &QAction::triggered, this, &DotWindow::openSettings);

    QAction *aboutAction = menu->addAction(QStringLiteral("关于 NanoTranslator…"));
    connect(aboutAction, &QAction::triggered, this, &DotWindow::showAbout);

    menu->addSeparator();

    QAction *quitAction = menu->addAction(QStringLiteral("退出"));
    connect(quitAction, &QAction::triggered, qApp, &QApplication::quit);

    menu->exec(event->globalPos());
    menu->deleteLater();
    restartIdle();
}

bool DotWindow::eventFilter(QObject *watched, QEvent *event)
{
    switch (event->type()) {
    case QEvent::MouseMove:
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonRelease:
    case QEvent::Wheel:
    case QEvent::KeyPress:
    case QEvent::FocusIn:
        touchIdle();
        break;
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}
