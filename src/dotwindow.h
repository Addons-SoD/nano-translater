#pragma once

#include <QElapsedTimer>
#include <QLabel>
#include <QPoint>
#include <QPropertyAnimation>
#include <QRect>
#include <QTextEdit>
#include <QTimer>
#include <QWidget>

#include "appconfig.h"

class QHBoxLayout;
class QVBoxLayout;
class Translator;

// 面板右上角的可点击标签（用于「收起」）。
class ClickLabel : public QLabel
{
    Q_OBJECT

public:
    explicit ClickLabel(const QString &text, QWidget *parent = nullptr);

signals:
    void clicked();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
};

// 输入框：Enter 翻译、Shift+Enter 换行、Esc 收起。
class InputEdit : public QTextEdit
{
    Q_OBJECT

public:
    using QTextEdit::QTextEdit;

signals:
    void submitted();
    void dismissed();

protected:
    void keyPressEvent(QKeyEvent *event) override;
};

class DotWindow : public QWidget
{
    Q_OBJECT

public:
    explicit DotWindow(const AppConfig &cfg, QWidget *parent = nullptr);

    // 打开 API Key 设置对话框（右键菜单与 --settings 命令行都会用）。
    void openSettings();

    enum class OutputKind { Normal, Busy, Error };

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void buildUi();
    void expand();
    void collapse();
    void toggleExpanded();

    void relayout(bool animate);
    void animateGeometry(const QRect &target);
    void updateMask();
    void applyPinned(bool pinned);
    void flashSaved();

    void onTextChanged();
    void updateDirection(const QString &text);
    void requestTranslate();
    void onTranslated(int requestId, const QString &text, const QString &error);
    void setOutput(const QString &text, OutputKind kind);
    void savePosition();

    bool roundShape() const;
    int panelWidth() const;
    QRect availableGeometry() const;
    QPoint clampOrigin(const QPoint &origin, const QSize &size) const;

    AppConfig m_cfg;
    Translator *m_translator = nullptr;

    QWidget *m_content = nullptr;
    QVBoxLayout *m_contentLayout = nullptr;
    QLabel *m_directionLabel = nullptr;
    ClickLabel *m_closeLabel = nullptr;
    InputEdit *m_input = nullptr;
    QTextEdit *m_output = nullptr;

    QTimer m_debounce;
    QPropertyAnimation *m_animation = nullptr;

    bool m_expanded = false;
    bool m_hover = false;
    bool m_pressed = false;
    bool m_dragged = false;
    QPoint m_pressGlobal;
    QPoint m_pressOrigin;
    QPoint m_dotPos;

    bool m_outputVisible = false;
    int m_pendingId = 0;
    QString m_inflightText;
    QString m_lastTranslated;

    bool m_flash = false;
    QElapsedTimer m_flashTimer;

    QRect m_lastTarget;
};
