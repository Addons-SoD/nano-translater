#include "appicon.h"
#include "dotwindow.h"
#include "version.h"

#include <QApplication>
#include <QFont>
#include <QGuiApplication>
#include <QTimer>

int main(int argc, char *argv[])
{
    // 高分屏下不做取整，保持半透明圆点的清晰度。
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("NanoTranslator"));
    app.setApplicationDisplayName(QStringLiteral("NanoTranslator"));
    app.setApplicationVersion(QString::fromLatin1(NANO_TRANSLATOR_VERSION));
    app.setWindowIcon(nanoAppIcon());

    QFont font = app.font();
    font.setFamilies({QStringLiteral("Microsoft YaHei UI"),
                      QStringLiteral("Microsoft YaHei"),
                      QStringLiteral("Segoe UI")});
    app.setFont(font);

    DotWindow window(AppConfig::load());
    window.show();

    if (app.arguments().contains(QStringLiteral("--settings")))
        QTimer::singleShot(300, &window, &DotWindow::openSettings);
    else if (app.arguments().contains(QStringLiteral("--about")))
        QTimer::singleShot(300, &window, &DotWindow::showAbout);

    return app.exec();
}
