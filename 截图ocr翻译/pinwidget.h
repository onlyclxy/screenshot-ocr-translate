#pragma once

#include <QWidget>
#include <QPixmap>

class QLabel;
class QTimer;
class QScreen;

// “原图擦除 + 译文回填”后的贴图：无边框、置顶，几何位置与原截图选区完全一致，
// 直接覆盖在原画面位置上（位置替换），而不是另开一个结果窗口。
// 左键点击 / Esc 关闭（恢复原画面）；右键菜单可复制图片、复制译文/原文文字或关闭。
class TranslatedPin : public QWidget
{
    Q_OBJECT
public:
    TranslatedPin(const QPixmap& image, const QRect& globalLogicalRect,
                  const QString& sourceText, const QString& translatedText);

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void copyImage();
    void copyText(const QString& text, const QString& what);
    void showToast(const QString& text);

    QPixmap m_image;
    QString m_sourceText;
    QString m_translatedText;
    QString m_hoverHint;
    bool m_hovered = false;
    QTimer* m_toastTimer = nullptr;
};

// 截图区域旁的小提示（加载中 / 错误提示）：无边框、置顶、不抢焦点、不进任务栏。
class TranslateTip : public QWidget
{
    Q_OBJECT
public:
    TranslateTip(const QRect& anchorGlobalRect, QScreen* screen);

    void setMessage(const QString& text, bool error);

signals:
    void dismissed();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void reposition();

    QLabel* m_label = nullptr;
    QRect m_anchorRect;
    QScreen* m_screen = nullptr;
    bool m_error = false;
};
