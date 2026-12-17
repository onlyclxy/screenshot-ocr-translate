#include "stdafx.h"
#include "trayapp.h"

#include "apiclient.h"
#include "globalhotkey.h"
#include "overlay.h"
#include "pinwidget.h"
#include "resultwindow.h"
#include "settingsdialog.h"

namespace {

const int kHotkeyIdText = 0x4A54;   // 'JT'
const int kHotkeyIdImage = 0x4A55;

QPixmap renderIconPixmap(int size)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    const qreal s = size;

    // 蓝色圆角底
    QLinearGradient gradient(0, 0, s, s);
    gradient.setColorAt(0.0, QColor(0x2b, 0x8c, 0xff));
    gradient.setColorAt(1.0, QColor(0x14, 0x55, 0xc8));
    p.setPen(Qt::NoPen);
    p.setBrush(gradient);
    p.drawRoundedRect(QRectF(s * 0.06, s * 0.06, s * 0.88, s * 0.88), s * 0.22, s * 0.22);

    // 取景框四角
    QPen pen(QColor(255, 255, 255, 235), qMax(1.0, s * 0.07));
    pen.setCapStyle(Qt::SquareCap);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    const qreal m = s * 0.21;
    const qreal len = s * 0.13;
    p.drawLine(QPointF(m, m + len), QPointF(m, m));
    p.drawLine(QPointF(m, m), QPointF(m + len, m));
    p.drawLine(QPointF(s - m - len, m), QPointF(s - m, m));
    p.drawLine(QPointF(s - m, m), QPointF(s - m, m + len));
    p.drawLine(QPointF(m, s - m - len), QPointF(m, s - m));
    p.drawLine(QPointF(m, s - m), QPointF(m + len, s - m));
    p.drawLine(QPointF(s - m - len, s - m), QPointF(s - m, s - m));
    p.drawLine(QPointF(s - m, s - m), QPointF(s - m, s - m - len));

    // 中间“译”字
    QFont f(QStringLiteral("Microsoft YaHei"));
    f.setBold(true);
    f.setPixelSize(qMax(8, qRound(s * 0.40)));
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRectF(0, s * 0.04, s, s * 0.92), Qt::AlignCenter, QStringLiteral("译"));
    return pm;
}

} // namespace

QIcon createAppIcon()
{
    QIcon icon;
    for (int size : {16, 20, 24, 32, 48, 64, 128})
        icon.addPixmap(renderIconPixmap(size));
    return icon;
}

TrayApp::TrayApp(QObject* parent)
    : QObject(parent)
{
    m_config = AppConfig::load();

    m_hotkey = new GlobalHotkey(kHotkeyIdText, this);
    m_hotkeyImage = new GlobalHotkey(kHotkeyIdImage, this);
    m_capture = new CaptureController(this);
    m_api = new ApiClient(this);

    connect(m_hotkey, &GlobalHotkey::activated, this, &TrayApp::startCapture);
    connect(m_hotkeyImage, &GlobalHotkey::activated, this, &TrayApp::startCaptureImage);

    connect(m_capture, &CaptureController::captured, this, &TrayApp::handleCaptured);
    connect(m_capture, &CaptureController::failed, this, [this](const QString& reason) {
        if (m_tray)
            m_tray->showMessage(QStringLiteral("截图失败"), reason, QSystemTrayIcon::Warning, 4000);
    });

    // ---- 文字翻译：结果浮窗 ----
    connect(m_api, &ApiClient::stageChanged, this, [this](const QString& stage) {
        if (m_result && !m_imageMode)
            m_result->setStage(stage);
    });
    connect(m_api, &ApiClient::finished, this,
            [this](const QString& sourceText, const QString& translatedText, const QString& error) {
        if (!m_result)
            return;
        if (!error.isEmpty())
            m_result->showError(error);
        else
            m_result->showResult(sourceText, translatedText);
    });

    // ---- 图片翻译：原位贴图覆盖截图区域 ----
    connect(m_api, &ApiClient::stageChanged, this, [this](const QString& stage) {
        if (m_imageMode && m_tip)
            m_tip->setMessage(stage, false);
    });
    connect(m_api, &ApiClient::pictureFinished, this, &TrayApp::handlePictureFinished);

    setupTray();

    QString hotkeyError;
    const bool hotkeyOk = applyHotkey(m_hotkey, m_config.hotkey, &hotkeyError);
    QString imageHotkeyError;
    const bool imageHotkeyOk = applyHotkey(m_hotkeyImage, m_config.hotkeyImage, &imageHotkeyError);
    updateTrayUi();

    if (!hotkeyOk && !m_config.hotkey.isEmpty()) {
        QTimer::singleShot(1000, this, [this, hotkeyError]() {
            if (m_tray) {
                m_tray->showMessage(QStringLiteral("全局快捷键注册失败"),
                    QStringLiteral("文字翻译快捷键 %1 无法注册：%2\n请在右键菜单“设置”中更换快捷键。").arg(m_config.hotkey, hotkeyError),
                    QSystemTrayIcon::Warning, 6000);
            }
        });
    }
    if (!imageHotkeyOk && !m_config.hotkeyImage.isEmpty()) {
        QTimer::singleShot(1200, this, [this, imageHotkeyError]() {
            if (m_tray) {
                m_tray->showMessage(QStringLiteral("全局快捷键注册失败"),
                    QStringLiteral("图片翻译快捷键 %1 无法注册：%2\n请在右键菜单“设置”中更换快捷键。").arg(m_config.hotkeyImage, imageHotkeyError),
                    QSystemTrayIcon::Warning, 6000);
            }
        });
    }
    if (!m_config.hasBaiduConfig() || !m_config.hasDeeplConfig()) {
        QTimer::singleShot(1500, this, [this]() {
            if (m_tray) {
                m_tray->showMessage(QStringLiteral("截图 OCR 翻译"),
                    QStringLiteral("尚未配置百度 OCR 或 DeepL API Key，请右键托盘图标打开“设置”进行配置。"),
                    QSystemTrayIcon::Information, 6000);
            }
        });
    }
}

TrayApp::~TrayApp()
{
}

void TrayApp::setupTray()
{
    m_menu = new QMenu();

    m_captureAction = m_menu->addAction(QStringLiteral("截图翻译（文字）"));
    // 只用于菜单上展示快捷键文字，不通过窗口快捷键触发（实际触发走全局热键）
    m_captureAction->setShortcutContext(Qt::WidgetShortcut);
    connect(m_captureAction, &QAction::triggered, this, &TrayApp::startCapture);

    m_captureImageAction = m_menu->addAction(QStringLiteral("截图图片翻译（原图擦除回填）"));
    m_captureImageAction->setShortcutContext(Qt::WidgetShortcut);
    connect(m_captureImageAction, &QAction::triggered, this, &TrayApp::startCaptureImage);

    m_menu->addSeparator();

    m_settingsAction = m_menu->addAction(QStringLiteral("设置..."));
    connect(m_settingsAction, &QAction::triggered, this, &TrayApp::openSettings);

    m_menu->addSeparator();

    m_quitAction = m_menu->addAction(QStringLiteral("退出"));
    connect(m_quitAction, &QAction::triggered, this, [this]() {
        if (m_tray)
            m_tray->hide();
        qApp->quit();
    });

    m_tray = new QSystemTrayIcon(createAppIcon(), this);
    m_tray->setContextMenu(m_menu);
    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick)
            startCapture();
    });
    m_tray->show();
}

void TrayApp::updateTrayUi()
{
    const QKeySequence seq = QKeySequence::fromString(m_config.hotkey, QKeySequence::PortableText);
    const bool active = m_hotkey->isRegistered() && !seq.isEmpty();
    m_captureAction->setShortcut(active ? seq : QKeySequence());

    const QKeySequence seqImage = QKeySequence::fromString(m_config.hotkeyImage, QKeySequence::PortableText);
    const bool activeImage = m_hotkeyImage->isRegistered() && !seqImage.isEmpty();
    m_captureImageAction->setShortcut(activeImage ? seqImage : QKeySequence());

    if (!m_tray)
        return;
    QString tip = QStringLiteral("截图 OCR 翻译\n右键：截图翻译 / 图片翻译 / 设置");
    if (active)
        tip = QStringLiteral("截图 OCR 翻译\n文字翻译快捷键：%1").arg(seq.toString(QKeySequence::NativeText)) + QLatin1Char('\n') + tip;
    if (activeImage)
        tip = QStringLiteral("截图 OCR 翻译\n图片翻译快捷键：%1").arg(seqImage.toString(QKeySequence::NativeText)) + QLatin1Char('\n') + tip;
    m_tray->setToolTip(tip);
}

bool TrayApp::applyHotkey(GlobalHotkey* hotkey, const QString& keyText, QString* error)
{
    const QKeySequence seq = QKeySequence::fromString(keyText, QKeySequence::PortableText);
    return hotkey->registerShortcut(seq, error);
}

void TrayApp::startCaptureInternal(bool imageMode)
{
    if (m_settingsOpen || m_capture->isActive())
        return;
    m_imageMode = imageMode;
    m_capture->start();
}

void TrayApp::startCapture()
{
    startCaptureInternal(false);
}

void TrayApp::startCaptureImage()
{
    startCaptureInternal(true);
}

void TrayApp::openSettings()
{
    if (m_settingsOpen)
        return;
    m_settingsOpen = true;
    SettingsDialog dialog(m_config);
    const int result = dialog.exec();
    m_settingsOpen = false;
    if (result != QDialog::Accepted)
        return;

    m_config = dialog.config();

    // 注册快捷键；注册失败（被占用/不支持的按键）的不保留，避免出现“看起来设了却不生效”
    QStringList warnings;
    QString error;
    if (!applyHotkey(m_hotkey, m_config.hotkey, &error)) {
        if (!m_config.hotkey.isEmpty()) {
            warnings << QStringLiteral("文字翻译快捷键 %1 无法注册：%2").arg(m_config.hotkey, error);
            m_config.hotkey.clear();
            applyHotkey(m_hotkey, m_config.hotkey, nullptr);
        }
    }
    error.clear();
    if (!applyHotkey(m_hotkeyImage, m_config.hotkeyImage, &error)) {
        if (!m_config.hotkeyImage.isEmpty()) {
            warnings << QStringLiteral("图片翻译快捷键 %1 无法注册：%2").arg(m_config.hotkeyImage, error);
            m_config.hotkeyImage.clear();
            applyHotkey(m_hotkeyImage, m_config.hotkeyImage, nullptr);
        }
    }
    m_config.save();
    updateTrayUi();

    if (!warnings.isEmpty()) {
        QMessageBox::warning(nullptr, QStringLiteral("快捷键注册失败"),
            warnings.join(QLatin1Char('\n')) + QStringLiteral("\n\n未注册成功的快捷键已恢复为不启用，请重新设置其他组合键。"));
    }
}

void TrayApp::closeTip()
{
    if (m_tip) {
        m_tip->hide();
        m_tip->deleteLater();
        m_tip = nullptr;
    }
}

void TrayApp::handleCaptured(const QPixmap& pixmap, const QRect& globalRect, qreal dpr, QScreen* screen)
{
    Q_UNUSED(dpr);

    if (m_imageMode) {
        // 图片翻译：不新建结果窗口，只在选区旁显示一个轻量提示，完成后原位贴图
        m_lastCaptureRect = globalRect;
        m_lastCaptureScreen = screen;
        closeTip();
        m_tip = new TranslateTip(globalRect, screen);
        m_tip->setMessage(QStringLiteral("正在识别并翻译图片…"), false);
        connect(m_tip.data(), &TranslateTip::dismissed, this, [this]() {
            closeTip();
            if (m_api->isBusy())
                m_api->cancel();
        });
        m_tip->show();
        m_api->translatePicture(pixmap, m_config);
        return;
    }

    if (!m_result) {
        m_result = new ResultWindow();
        connect(m_result.data(), &QObject::destroyed, this, [this]() {
            // 用户关闭结果窗口时取消还没完成的请求
            m_api->cancel();
        });
    }
    m_result->showLoading(globalRect, screen, QStringLiteral("正在识别图片中的文字…"));
    m_api->translateImage(pixmap, m_config);
}

void TrayApp::handlePictureFinished(const QPixmap& image, const QString& sourceText,
                                    const QString& translatedText, const QString& error)
{
    if (!m_imageMode)
        return;

    if (!error.isEmpty()) {
        // 失败：不再弹大窗口，把提示直接显示在选区旁（点击关闭）
        if (!m_tip) {
            m_tip = new TranslateTip(m_lastCaptureRect, m_lastCaptureScreen);
            connect(m_tip.data(), &TranslateTip::dismissed, this, &TrayApp::closeTip);
            m_tip->show();
        }
        m_tip->setMessage(QStringLiteral("图片翻译失败：%1\n（点击此处关闭）").arg(error), true);
        m_tip->raise();
        return;
    }

    closeTip();
    // 关闭上一张贴图后，把新译文图按原选区几何原位贴到截图上（位置替换）
    if (m_pin)
        m_pin->close();
    m_pin = new TranslatedPin(image, m_lastCaptureRect, sourceText, translatedText);
    m_pin->show();
    m_pin->raise();
    m_pin->activateWindow();
}
