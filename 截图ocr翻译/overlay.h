#pragma once

#include <QWidget>
#include <QPixmap>
#include <QList>

class QScreen;

// 单个屏幕上的全屏截图遮罩（每个屏幕一个，天然适配多屏混合 DPI）
class SelectionOverlay : public QWidget
{
    Q_OBJECT
public:
    SelectionOverlay(QScreen* screen, const QPixmap& nativePixels, qreal dpr);

    QScreen* targetScreen() const { return m_screen; }
    const QPixmap& nativePixels() const { return m_pixels; }
    qreal captureDpr() const { return m_dpr; }

signals:
    void selectionFinished(const QRect& rect);   // 控件逻辑坐标
    void selectionCancelled();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    QRect selectionRect() const;
    qreal pixelDpr() const;

    QPixmap m_pixels;      // 设备像素（devicePixelRatio 固定为 1）
    qreal m_dpr = 1.0;     // 屏幕缩放因子
    QScreen* m_screen = nullptr;
    QPoint m_start;
    QPoint m_current;
    bool m_pressed = false;
    bool m_hasSelection = false;
};

// 截图会话控制器：抓取所有屏幕 -> 显示遮罩 -> 裁剪选区
class CaptureController : public QObject
{
    Q_OBJECT
public:
    explicit CaptureController(QObject* parent = nullptr);
    ~CaptureController() override;

    void start();
    bool isActive() const { return !m_overlays.isEmpty(); }

signals:
    // nativePixmap 为设备像素（未乘 DPI），globalLogicalRect 为跨屏逻辑坐标
    void captured(const QPixmap& nativePixmap, const QRect& globalLogicalRect, qreal dpr, QScreen* screen);
    void cancelled();
    void failed(const QString& reason);

private:
    void finishSelection(SelectionOverlay* overlay, const QRect& rect);
    void cancelCapture();
    void closeAllOverlays();

    QList<SelectionOverlay*> m_overlays;
    bool m_done = false;
};
