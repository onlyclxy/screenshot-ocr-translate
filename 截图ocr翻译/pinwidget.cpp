#include "stdafx.h"
#include "pinwidget.h"

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {

// Win11 下取消无边框窗口的圆角，尽量让贴图与原截图区域像素级贴合；旧系统调用失败无影响
void disableRoundedCorners(QWidget* window)
{
#ifdef Q_OS_WIN
    const HWND hwnd = reinterpret_cast<HWND>(window->winId());
    using DwmSetWindowAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    if (HMODULE dwm = LoadLibraryW(L"dwmapi.dll")) {
        auto fn = reinterpret_cast<DwmSetWindowAttributeFn>(GetProcAddress(dwm, "DwmSetWindowAttribute"));
        if (fn) {
            const DWORD kDwmwaWindowCornerPreference = 33;
            const DWORD kDwmwcpDoNotRound = 1;
            fn(hwnd, kDwmwaWindowCornerPreference, &kDwmwcpDoNotRound, sizeof(kDwmwcpDoNotRound));
        }
        FreeLibrary(dwm);
    }
#else
    Q_UNUSED(window);
#endif
}

} // namespace

// ============================ TranslatedPin ============================

TranslatedPin::TranslatedPin(const QPixmap& image, const QRect& globalLogicalRect,
                             const QString& sourceText, const QString& translatedText)
    : QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::NoDropShadowWindowHint)
    , m_image(image)
    , m_sourceText(sourceText)
    , m_translatedText(translatedText)
    , m_hoverHint(QStringLiteral("点击关闭 · 右键更多"))
{
    setWindowTitle(QStringLiteral("译文贴图"));
    setAttribute(Qt::WA_DeleteOnClose, true);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);

    m_toastTimer = new QTimer(this);
    m_toastTimer->setSingleShot(true);
    m_toastTimer->setInterval(1500);
    connect(m_toastTimer, &QTimer::timeout, this, [this]() {
        m_hoverHint = QStringLiteral("点击关闭 · 右键更多");
        update();
    });

    // 贴图窗口的几何 = 原截图选区的全局逻辑坐标，正好覆盖原区域
    setGeometry(globalLogicalRect);
}

void TranslatedPin::showEvent(QShowEvent* event)
{
    disableRoundedCorners(this);
    QWidget::showEvent(event);
}

void TranslatedPin::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    // 译文图（设备像素、DPR=1）拉伸铺满控件逻辑尺寸 = 原选区逻辑尺寸，实现原位替换
    p.drawPixmap(rect(), m_image);

    if (!m_hovered)
        return;

    // 悬停时才画出可交互的提示，平时与原画面无差别
    p.setPen(QPen(QColor(0, 160, 255), 2));
    p.setBrush(Qt::NoBrush);
    p.drawRect(rect().adjusted(1, 1, -1, -1));

    QFont f = font();
    f.setPointSizeF(9.0);
    p.setFont(f);
    const QFontMetrics fm(f);
    const QString hint = m_hoverHint;
    const int tw = fm.horizontalAdvance(hint) + 16;
    const int th = fm.height() + 8;
    if (width() >= tw + 8 && height() >= th + 8) {
        const QRect box(width() - tw - 4, 4, tw, th);
        p.fillRect(box, QColor(0, 0, 0, 190));
        p.setPen(Qt::white);
        p.drawText(box, Qt::AlignCenter, hint);
    }
}

void TranslatedPin::enterEvent(QEnterEvent* event)
{
    m_hovered = true;
    update();
    QWidget::enterEvent(event);
}

void TranslatedPin::leaveEvent(QEvent* event)
{
    m_hovered = false;
    update();
    QWidget::leaveEvent(event);
}

void TranslatedPin::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        close();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void TranslatedPin::contextMenuEvent(QContextMenuEvent* event)
{
    QMenu menu(this);
    QAction* copyImgAct = menu.addAction(QStringLiteral("复制译文图片"));
    QAction* copyDstAct = menu.addAction(QStringLiteral("复制译文文字"));
    QAction* copySrcAct = menu.addAction(QStringLiteral("复制原文文字"));
    copyDstAct->setEnabled(!m_translatedText.isEmpty());
    copySrcAct->setEnabled(!m_sourceText.isEmpty());
    menu.addSeparator();
    QAction* closeAct = menu.addAction(QStringLiteral("关闭贴图（恢复原画面）"));

    QAction* chosen = menu.exec(event->globalPos());
    if (chosen == copyImgAct)
        copyImage();
    else if (chosen == copyDstAct)
        copyText(m_translatedText, QStringLiteral("译文"));
    else if (chosen == copySrcAct)
        copyText(m_sourceText, QStringLiteral("原文"));
    else if (chosen == closeAct)
        close();
    event->accept();
}

void TranslatedPin::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        close();
        return;
    }
    QWidget::keyPressEvent(event);
}

void TranslatedPin::copyImage()
{
    if (m_image.isNull())
        return;
    QGuiApplication::clipboard()->setPixmap(m_image);
    showToast(QStringLiteral("已复制图片"));
}

void TranslatedPin::copyText(const QString& text, const QString& what)
{
    if (text.isEmpty())
        return;
    QGuiApplication::clipboard()->setText(text);
    showToast(QStringLiteral("已复制%1").arg(what));
}

void TranslatedPin::showToast(const QString& text)
{
    m_hovered = true;
    m_hoverHint = text;
    update();
    m_toastTimer->start();
}

// ============================ TranslateTip ============================

TranslateTip::TranslateTip(const QRect& anchorGlobalRect, QScreen* screen)
    : QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::NoDropShadowWindowHint)
    , m_anchorRect(anchorGlobalRect)
    , m_screen(screen)
{
    setWindowTitle(QStringLiteral("图片翻译"));
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 9, 14, 9);
    layout->setSpacing(0);

    m_label = new QLabel(this);
    m_label->setWordWrap(true);
    m_label->setTextInteractionFlags(Qt::NoTextInteraction);
    layout->addWidget(m_label);
}

void TranslateTip::setMessage(const QString& text, bool error)
{
    m_error = error;
    m_label->setText(text);
    m_label->setStyleSheet(error
        ? QStringLiteral("color: #ffb4b4; background: transparent;")
        : QStringLiteral("color: white; background: transparent;"));

    // 按文字宽度（上限 420）折行后算出确定尺寸，避免布局反复抖动
    const QFontMetrics fm(m_label->font());
    const QRect bound = fm.boundingRect(QRect(0, 0, 420, 4000), Qt::TextWordWrap, text);
    const QSize textSize(qMin(bound.width() + 2, 420), bound.height() + 2);
    m_label->setFixedSize(textSize);
    setFixedSize(textSize.width() + 28, textSize.height() + 18);
    reposition();
    update();
}

void TranslateTip::reposition()
{
    QScreen* scr = m_screen ? m_screen : QGuiApplication::screenAt(m_anchorRect.center());
    if (!scr)
        scr = QGuiApplication::primaryScreen();
    if (!scr)
        return;

    const QRect avail = scr->availableGeometry();
    const QSize sz = size();
    const int maxX = qMax(avail.left(), avail.right() - sz.width() + 1);
    const int maxY = qMax(avail.top(), avail.bottom() - sz.height() + 1);

    const int x = qBound(avail.left(), m_anchorRect.left(), maxX);
    int y = m_anchorRect.top() - sz.height() - 8;   // 优先放在选区上方
    if (y < avail.top())
        y = m_anchorRect.top() + 8;                 // 上方放不下就放到选区内部左上角
    move(x, qBound(avail.top(), y, maxY));
}

void TranslateTip::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(m_error ? QColor(207, 34, 46, 230) : QColor(0, 160, 255, 170), 1));
    p.setBrush(QColor(28, 28, 30, 230));
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);
}

void TranslateTip::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton || event->button() == Qt::RightButton) {
        emit dismissed();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void TranslateTip::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        emit dismissed();
        return;
    }
    QWidget::keyPressEvent(event);
}
