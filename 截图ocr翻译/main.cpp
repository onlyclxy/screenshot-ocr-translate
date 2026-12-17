#include "stdafx.h"
#include "trayapp.h"

int main(int argc, char* argv[])
{
    QCoreApplication::setOrganizationName(QStringLiteral("JieTuOCR"));
    QCoreApplication::setApplicationName(QStringLiteral("JieTuOCR"));

    // 多屏混合 DPI：保留 125% / 150% 这类小数缩放，不做取整
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    app.setWindowIcon(createAppIcon());

    // 单实例：避免重复启动导致多个托盘图标、全局快捷键冲突
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDir);
    QLockFile lock(dataDir + QStringLiteral("/app.lock"));
    if (!lock.tryLock(100)) {
        QMessageBox::information(nullptr, QStringLiteral("截图 OCR 翻译"),
                                 QStringLiteral("程序已经在运行，请在系统托盘中查看。"));
        return 0;
    }

    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        QMessageBox::critical(nullptr, QStringLiteral("截图 OCR 翻译"),
                              QStringLiteral("当前系统不支持系统托盘，程序无法运行。"));
        return 1;
    }

    TrayApp trayApp;
    const QStringList args = app.arguments();
    if (args.contains(QStringLiteral("--capture")))
        QTimer::singleShot(400, &trayApp, &TrayApp::startCapture);
    else if (args.contains(QStringLiteral("--capture-image")))
        QTimer::singleShot(400, &trayApp, &TrayApp::startCaptureImage);
    else if (args.contains(QStringLiteral("--settings")))
        QTimer::singleShot(400, &trayApp, &TrayApp::openSettings);
    return app.exec();
}
