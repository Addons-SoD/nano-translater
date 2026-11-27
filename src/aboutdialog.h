#pragma once

#include <QDialog>

// 「关于」窗口：展示版本号（来自项目根目录的 VERSION 文件）与项目信息。
class AboutDialog : public QDialog
{
    Q_OBJECT

public:
    explicit AboutDialog(QWidget *parent = nullptr);
};
