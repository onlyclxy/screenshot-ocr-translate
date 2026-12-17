#pragma once

#include <QObject>
#include <QPointer>
#include <QIcon>
#include <QSystemTrayIcon>

#include "config.h"

class QMenu;
class QAction;
class QScreen;
class QPixmap;
class GlobalHotkey;
class CaptureController;
class ApiClient;
class ResultWindow;
class TranslatedPin;
class TranslateTip;

// 程序图标（运行时绘制，无需资源文件）
QIcon createAppIcon();

// 托盘控制器：无主窗口，常驻系统托盘
class TrayApp : public QObject
{
    Q_OBJECT
public:
    explicit TrayApp(QObject* parent = nullptr);
    ~TrayApp() override;

    // 立即开始一次截图翻译（文字翻译；也可由命令行 --capture 触发，便于测试或外接快捷方式）
    void startCapture();
    // 立即开始一次截图图片翻译（原图擦除 + 译文回填；也可由命令行 --capture-image 触发）
    void startCaptureImage();
    // 打开设置窗口（也可由命令行 --settings 触发）
    void openSettings();

private:
    void setupTray();
    void updateTrayUi();
    bool applyHotkey(GlobalHotkey* hotkey, const QString& keyText, QString* error = nullptr);
    void startCaptureInternal(bool imageMode);
    void handleCaptured(const QPixmap& pixmap, const QRect& globalRect, qreal dpr, QScreen* screen);
    void handlePictureFinished(const QPixmap& image, const QString& sourceText,
                               const QString& translatedText, const QString& error);
    void closeTip();

    AppConfig m_config;
    QSystemTrayIcon* m_tray = nullptr;
    QMenu* m_menu = nullptr;
    QAction* m_captureAction = nullptr;
    QAction* m_captureImageAction = nullptr;
    QAction* m_settingsAction = nullptr;
    QAction* m_quitAction = nullptr;
    GlobalHotkey* m_hotkey = nullptr;
    GlobalHotkey* m_hotkeyImage = nullptr;
    CaptureController* m_capture = nullptr;
    ApiClient* m_api = nullptr;
    QPointer<ResultWindow> m_result;       // 文字翻译结果窗口
    QPointer<TranslatedPin> m_pin;         // 图片翻译：原位贴图
    QPointer<TranslateTip> m_tip;          // 图片翻译：加载/错误提示
    QRect m_lastCaptureRect;               // 最近一次截图的全局逻辑坐标
    QScreen* m_lastCaptureScreen = nullptr;
    bool m_settingsOpen = false;
    bool m_imageMode = false;
};
