#include "appicon.h"
#include "dotwindow.h"
#include "version.h"

#include <QApplication>
#include <QFont>
#include <QGuiApplication>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTimer>

namespace {

// 单实例锁：用本地套接字（Windows 上是命名管道）保证只有一个翻译器在跑。
// 名字带一段固定后缀，避免和别的程序撞车。
const char *kInstanceKey = "NanoTranslator-single-instance-9f2a7c";

// 返回 true 表示当前进程拿到了主权，应当继续启动；
// 返回 false 表示已有实例在跑（命令已经转交给它），当前进程应当直接退出。
bool claimSingleInstance(QLocalServer &server, QLocalSocket &probe, const QByteArray &command)
{
    const QString key = QString::fromLatin1(kInstanceKey);

    probe.connectToServer(key);
    if (probe.waitForConnected(300)) {
        probe.write(command);
        probe.waitForBytesWritten(300);
        return false;
    }

    // 没有在跑的实例：清掉可能残留的套接字再监听。
    QLocalServer::removeServer(key);
    if (server.listen(key))
        return true;

    // 监听失败说明另一个进程刚好抢先启动，再试一次把命令交给它。
    probe.connectToServer(key);
    if (probe.waitForConnected(600)) {
        probe.write(command);
        probe.waitForBytesWritten(300);
    }
    return false;
}

} // namespace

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

    const bool wantSettings = app.arguments().contains(QStringLiteral("--settings"));
    const bool wantAbout = app.arguments().contains(QStringLiteral("--about"));
    const QByteArray command = wantSettings ? QByteArrayLiteral("settings")
                                : wantAbout ? QByteArrayLiteral("about")
                                            : QByteArrayLiteral("activate");

    // 已经在跑就不再开第二个窗口，只把请求转给第一个实例。
    QLocalServer instanceServer;
    QLocalSocket instanceProbe;
    if (!claimSingleInstance(instanceServer, instanceProbe, command))
        return 0;

    DotWindow window(AppConfig::load());
    window.show();

    QObject::connect(&instanceServer, &QLocalServer::newConnection, &window,
                     [&instanceServer, &window] {
                         while (QLocalSocket *connection = instanceServer.nextPendingConnection()) {
                             QObject::connect(connection, &QLocalSocket::readyRead, connection,
                                              [&window, connection] {
                                                  const QByteArray request = connection->readAll();
                                                  if (request.contains("settings"))
                                                      window.openSettings();
                                                  else if (request.contains("about"))
                                                      window.showAbout();
                                                  else
                                                      window.bringToFront();
                                                  connection->disconnectFromServer();
                                              });
                             QObject::connect(connection, &QLocalSocket::disconnected,
                                              connection, &QLocalSocket::deleteLater);
                         }
                     });

    if (wantSettings)
        QTimer::singleShot(300, &window, &DotWindow::openSettings);
    else if (wantAbout)
        QTimer::singleShot(300, &window, &DotWindow::showAbout);

    return app.exec();
}
