#include "stdafx.h"
#include "overlay.h"

namespace {

const QColor kAccent(0x00, 0xA0, 0xFF);

// 把 grabWindow 的结果统一成“设备像素、DPR=1”的 QPixmap，避免不同平台上 DPR 标记不一致
QPixmap toNativePixels(QScreen* screen, const QPixmap& grabbed)
{
    const qreal dpr = screen->devicePixelRatio() > 0 ? screen->devicePixelRatio() : 1.0;
    const QSize logical = screen->geometry().size();
    QPixmap pm = grabbed;
    if (!qFuzzyCompare(dpr, 1.0) && pm.size() == logical) {
        // 抓取结果仍是逻辑尺寸（DPR 未生效），放大到物理像素
        pm = pm.scaled(logical * dpr, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
    pm.setDevicePixelRatio(1.0);
    return pm;
}

} // namespace

// ============================ SelectionOverlay ============================

SelectionOverlay::SelectionOverlay(QScreen* screen, const QPixmap& nativePixels, qreal dpr)
    : QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::NoDropShadowWindowHint)
    , m_pixels(nativePixels)
    , m_dpr(dpr > 0 ? dpr : 1.0)
    , m_screen(screen)
{
    setWindowTitle(QStringLiteral("选择截图区域"));
    setAttribute(Qt::WA_DeleteOnClose, false);
    setMouseTracking(true);
    setCursor(Qt::CrossCursor);
    setFocusPolicy(Qt::StrongFocus);
    setGeometry(screen->geometry());
}

qreal SelectionOverlay::pixelDpr() const
{
    return m_dpr;
}

QRect SelectionOverlay::selectionRect() const
{
    if (!m_pressed && !m_hasSelection)
        return QRect();
    const QRect r = QRect(m_start, m_current).normalized();
    return r.intersected(rect());
}

void SelectionOverlay::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const QRect full = rect();
    const qreal dpr = pixelDpr();
    const QPixmap& pix = m_pixels;

    // 1. 背景：把设备像素截图铺满整个遮罩（逻辑坐标）
    p.drawPixmap(QRectF(full), pix, QRectF(pix.rect()));

    const QRect sel = selectionRect();
    const QRectF selF(sel);
    const QRectF selSrc(sel.x() * dpr, sel.y() * dpr, sel.width() * dpr, sel.height() * dpr);

    const QColor dimColor(0, 0, 0, 120);
    if (sel.isValid() && !sel.isEmpty()) {
        // 2. 选区内部恢复原始亮度
        p.save();
        p.setClipRect(sel);
        p.drawPixmap(selF, pix, selSrc);
        p.restore();

        // 3. 选区外部压暗
        QRegion outside(full);
        outside -= QRegion(sel);
        p.save();
        p.setClipRegion(outside);
        p.fillRect(full, dimColor);
        p.restore();

        // 4. 选区边框
        QPen pen(kAccent, 2);
        pen.setJoinStyle(Qt::MiterJoin);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawRect(sel);

        // 5. 像素尺寸标签
        const int pw = qRound(sel.width() * dpr);
        const int ph = qRound(sel.height() * dpr);
        const QString text = QStringLiteral("%1 × %2").arg(pw).arg(ph);
        QFont f = font();
        f.setPointSizeF(9.5);
        p.setFont(f);
        const QFontMetrics fm(f);
        const int tw = fm.horizontalAdvance(text) + 14;
        const int th = fm.height() + 6;
        int lx = sel.left();
        int ly = sel.top() - th - 4;
        if (ly < 4)
            ly = sel.top() + 4;
        if (lx + tw > full.width() - 4)
            lx = full.width() - tw - 4;
        if (lx < 4)
            lx = 4;
        const QRect box(lx, ly, tw, th);
        p.fillRect(box, QColor(0, 0, 0, 205));
        p.setPen(Qt::white);
        p.drawText(box, Qt::AlignCenter, text);
    } else {
        // 未开始框选：整体压暗
        p.fillRect(full, dimColor);

        if (underMouse()) {
            // 十字参考线
            QPen guide(QColor(255, 255, 255, 100), 1);
            p.setPen(guide);
            p.drawLine(m_current.x(), 0, m_current.x(), full.height());
            p.drawLine(0, m_current.y(), full.width(), m_current.y());

            // 操作提示
            const QString hint = QStringLiteral("拖动鼠标框选要翻译的区域    Esc / 右键 取消");
            QFont f = font();
            f.setPointSizeF(11);
            p.setFont(f);
            const QFontMetrics fm(f);
            const int tw = fm.horizontalAdvance(hint) + 28;
            const int th = fm.height() + 16;
            const QRect box((full.width() - tw) / 2, qMax(24, full.height() / 12), tw, th);
            p.fillRect(box, QColor(0, 0, 0, 190));
            p.setPen(Qt::white);
            p.drawText(box, Qt::AlignCenter, hint);
        }
    }
}

void SelectionOverlay::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        m_pressed = true;
        m_hasSelection = false;
        m_start = event->position().toPoint();
        m_current = m_start;
        update();
        event->accept();
        return;
    }
    if (event->button() == Qt::RightButton) {
        emit selectionCancelled();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void SelectionOverlay::mouseMoveEvent(QMouseEvent* event)
{
    m_current = event->position().toPoint();
    update();
    event->accept();
}

void SelectionOverlay::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && m_pressed) {
        m_pressed = false;
        m_current = event->position().toPoint();
        // 此时 m_pressed 已复位，直接按起止点计算选区
        const QRect r = QRect(m_start, m_current).normalized().intersected(rect());
        if (r.width() >= 5 && r.height() >= 5) {
            m_hasSelection = true;
            update();
            emit selectionFinished(r);
        } else {
            // 选区太小，视为误触，留在遮罩上让用户重新框选
            m_hasSelection = false;
            update();
        }
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void SelectionOverlay::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        emit selectionCancelled();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

// ============================ CaptureController ============================

CaptureController::CaptureController(QObject* parent)
    : QObject(parent)
{
}

CaptureController::~CaptureController()
{
    closeAllOverlays();
}

void CaptureController::start()
{
    if (isActive())
        return;

    QList<QPair<QScreen*, QPixmap>> grabs;
    const QList<QScreen*> screens = QGuiApplication::screens();
    for (QScreen* screen : screens) {
        const QPixmap grabbed = screen->grabWindow(0);
        if (grabbed.isNull())
            continue;
        grabs.append(qMakePair(screen, toNativePixels(screen, grabbed)));
    }
    if (grabs.isEmpty()) {
        emit failed(QStringLiteral("无法截取屏幕画面"));
        return;
    }

    m_done = false;
    for (const auto& grab : grabs) {
        QScreen* screen = grab.first;
        QPixmap pixels = grab.second;
        const qreal dpr = screen->devicePixelRatio() > 0 ? screen->devicePixelRatio() : 1.0;
        auto* overlay = new SelectionOverlay(screen, pixels, dpr);
        m_overlays.append(overlay);
        connect(overlay, &SelectionOverlay::selectionFinished, this, [this, overlay](const QRect& r) {
            finishSelection(overlay, r);
        });
        connect(overlay, &SelectionOverlay::selectionCancelled, this, [this]() {
            cancelCapture();
        });
        overlay->show();
    }

    // 把焦点给鼠标所在的屏幕遮罩，保证 Esc 能收到
    QScreen* cursorScreen = QGuiApplication::screenAt(QCursor::pos());
    SelectionOverlay* focusOverlay = nullptr;
    for (SelectionOverlay* overlay : m_overlays) {
        if (overlay->targetScreen() == cursorScreen) {
            focusOverlay = overlay;
            break;
        }
    }
    if (!focusOverlay)
        focusOverlay = m_overlays.first();
    focusOverlay->raise();
    focusOverlay->activateWindow();
    focusOverlay->setFocus(Qt::OtherFocusReason);
}

void CaptureController::finishSelection(SelectionOverlay* overlay, const QRect& rect)
{
    if (m_done)
        return;
    m_done = true;

    QScreen* screen = overlay->targetScreen();
    const QPixmap pixels = overlay->nativePixels();
    const qreal dpr = overlay->captureDpr();
    closeAllOverlays();

    if (!screen || pixels.isNull()) {
        emit cancelled();
        return;
    }

    // 逻辑选区 -> 设备像素选区
    QRect nativeRect(qRound(rect.x() * dpr), qRound(rect.y() * dpr),
                     qRound(rect.width() * dpr), qRound(rect.height() * dpr));
    nativeRect = nativeRect.intersected(QRect(0, 0, pixels.width(), pixels.height()));
    if (nativeRect.width() < 2 || nativeRect.height() < 2) {
        emit cancelled();
        return;
    }

    QPixmap crop = pixels.copy(nativeRect);
    crop.setDevicePixelRatio(1.0);
    const QRect globalRect(screen->geometry().topLeft() + rect.topLeft(), rect.size());
    emit captured(crop, globalRect, dpr, screen);
}

void CaptureController::cancelCapture()
{
    if (m_done || m_overlays.isEmpty())
        return;
    m_done = true;
    closeAllOverlays();
    emit cancelled();
}

void CaptureController::closeAllOverlays()
{
    const QList<SelectionOverlay*> overlays = m_overlays;
    m_overlays.clear();
    for (SelectionOverlay* overlay : overlays) {
        if (!overlay)
            continue;
        overlay->disconnect(this);
        overlay->hide();
        overlay->deleteLater();
    }
}
