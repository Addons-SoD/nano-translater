#include "dotwindow.h"

#include "settingsdialog.h"
#include "translator.h"

#include <QAbstractAnimation>
#include <QApplication>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QCursor>
#include <QFont>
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
constexpr int kMaxOutputHeight = 320;
constexpr int kScrollBarReserve = 6; // 竖直滚动条预留宽度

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
        });
        menu->addSeparator();
        QAction *selectAllAction = menu->addAction(QStringLiteral("全选"));
        connect(selectAllAction, &QAction::triggered, m_output, &QTextEdit::selectAll);
        menu->exec(m_output->mapToGlobal(pos));
        menu->deleteLater();
    });
    m_contentLayout->addWidget(m_output);

    m_content->setVisible(false);
    updateDirection(QString());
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
    QWidget::resizeEvent(event);
}

void DotWindow::showEvent(QShowEvent *event)
{
    updateMask();
    QWidget::showEvent(event);
}

void DotWindow::enterEvent(QEnterEvent *event)
{
    m_hover = true;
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
        outputHeight = documentHeight(m_output, textWidth, 20, kMaxOutputHeight);
        m_output->setFixedHeight(outputHeight);
    }
    m_output->setVisible(m_outputVisible);

    const int height = kTopPadding + kHeadHeight + 6 + inputHeight
                       + (m_outputVisible ? 6 + outputHeight : 0) + kPadding;

    const QRect target(clampOrigin(m_dotPos, QSize(width, height)), QSize(width, height));
    if (target == m_lastTarget)
        return;
    m_lastTarget = target;

    if (animate)
        animateGeometry(target);
    else
        setGeometry(target);
}

void DotWindow::expand()
{
    if (m_expanded)
        return;
    m_expanded = true;
    m_lastTarget = QRect();
    m_content->setVisible(true);
    relayout(true);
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
    m_lastTarget = QRect();
    m_content->setVisible(false);
    animateGeometry(QRect(clampOrigin(m_dotPos, QSize(kDotSize, kDotSize)), QSize(kDotSize, kDotSize)));
    savePosition();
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
}

void DotWindow::onTranslated(int requestId, const QString &text, const QString &error)
{
    if (requestId != m_pendingId)
        return;
    m_pendingId = 0;
    m_inflightText.clear();

    if (!error.isEmpty()) {
        setOutput(error, OutputKind::Error);
        return;
    }
    m_lastTranslated = m_input->toPlainText().trimmed();
    setOutput(text, OutputKind::Normal);
}

void DotWindow::openSettings()
{
    SettingsDialog dialog(m_cfg, this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    m_cfg.apiKey = dialog.apiKey();
    m_cfg.baseUrl = dialog.baseUrl();
    m_cfg.model = dialog.model();
    m_cfg.systemPrompt = dialog.systemPrompt();
    m_cfg.save();
    flashSaved();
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

    menu->addSeparator();

    QAction *quitAction = menu->addAction(QStringLiteral("退出"));
    connect(quitAction, &QAction::triggered, qApp, &QApplication::quit);

    menu->exec(event->globalPos());
    menu->deleteLater();
}
