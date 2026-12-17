#pragma once

#include <QDialog>

#include "config.h"

class QLineEdit;
class QComboBox;
class QKeySequenceEdit;
class QLabel;
class QPushButton;

// 设置窗口（卡片式布局）：
//   1. 百度 OCR（截图翻译-文字 用）
//   2. 百度图片翻译 V2.0（截图图片翻译-原图擦除回填 用）
//   3. DeepL（截图翻译-文字 用）
//   4. 全局快捷键
class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SettingsDialog(const AppConfig& config, QWidget* parent = nullptr);

    AppConfig config() const;

private:
    void buildUi();
    QWidget* buildBaiduCard();
    QWidget* buildBaiduPicCard();
    QWidget* buildDeeplCard();
    QWidget* buildHotkeyCard();
    void applyConfig(const AppConfig& cfg);
    void testBaidu();
    void testDeepl();
    void testBaiduPic();
    void setTestStatus(QLabel* label, const QString& text, const QString& color);
    void addPasswordToggle(QLineEdit* edit);

    QLineEdit* m_baiduKey = nullptr;
    QLineEdit* m_baiduSecret = nullptr;
    QComboBox* m_baiduType = nullptr;
    QComboBox* m_baiduLang = nullptr;
    QPushButton* m_baiduTestBtn = nullptr;
    QLabel* m_baiduStatus = nullptr;

    QLineEdit* m_picAppId = nullptr;
    QLineEdit* m_picToken = nullptr;
    QComboBox* m_picViewType = nullptr;
    QComboBox* m_picSource = nullptr;
    QComboBox* m_picTarget = nullptr;
    QPushButton* m_picTestBtn = nullptr;
    QLabel* m_picStatus = nullptr;

    QLineEdit* m_deeplKey = nullptr;
    QComboBox* m_deeplSource = nullptr;
    QComboBox* m_deeplTarget = nullptr;
    QPushButton* m_deeplTestBtn = nullptr;
    QLabel* m_deeplStatus = nullptr;

    QKeySequenceEdit* m_hotkeyEdit = nullptr;
    QKeySequenceEdit* m_hotkeyImageEdit = nullptr;
};
