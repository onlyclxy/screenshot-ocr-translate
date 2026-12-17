#pragma once

#include <QWidget>

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QScreen;

// 文字翻译结果浮窗：先显示加载状态，识别翻译完成后展示原文与译文
class ResultWindow : public QWidget
{
    Q_OBJECT
public:
    explicit ResultWindow(QWidget* parent = nullptr);

    void showLoading(const QRect& globalLogicalRect, QScreen* screen, const QString& message);
    void setStage(const QString& message);
    void showResult(const QString& sourceText, const QString& translatedText);
    void showError(const QString& error);

protected:
    void keyPressEvent(QKeyEvent* event) override;

private:
    void setStatus(const QString& text, const QString& color);
    void copyText(const QString& text, const QString& what);
    void positionNear(const QRect& anchor, QScreen* screen);

    QLabel* m_status = nullptr;
    QPlainTextEdit* m_translation = nullptr;
    QLabel* m_sourceTitle = nullptr;
    QPlainTextEdit* m_source = nullptr;
    QPushButton* m_copyTranslationBtn = nullptr;
    QPushButton* m_copySourceBtn = nullptr;
    QRect m_anchorRect;
    QScreen* m_anchorScreen = nullptr;
};
