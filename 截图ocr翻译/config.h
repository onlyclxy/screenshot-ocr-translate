#pragma once

#include <QString>

// 应用配置（保存到 %AppData%/JieTuOCR/JieTuOCR/config.ini）
struct AppConfig
{
    // ---- 百度 OCR（百度智能云 文字识别）----
    QString baiduApiKey;
    QString baiduSecretKey;
    QString baiduOcrType = QStringLiteral("accurate_basic");   // accurate_basic / general_basic
    QString baiduLanguage = QStringLiteral("auto_detect");     // language_type

    // ---- DeepL（文字翻译）----
    QString deeplApiKey;
    QString deeplSourceLang;                                    // 空 = 自动检测
    QString deeplTargetLang = QStringLiteral("ZH");

    // ---- 百度图片翻译 V2.0（原图擦除 + 译文回填，百度翻译开放平台）----
    QString baiduPicAppId;
    QString baiduPicToken;                                      // 控制台“API Key 管理”创建的 API Key，用作 Bearer Token
    QString baiduPicSourceLang = QStringLiteral("auto");        // auto / zh / en / jp / kor / fra ...
    QString baiduPicTargetLang = QStringLiteral("zh");          // zh / en / jp / kor / fra ...
    int baiduPicViewType = 1;                                   // 0 = 通用擦除，1 = 高精擦除

    // ---- 全局快捷键（空 = 不启用）----
    QString hotkey;                                             // 文字翻译，QKeySequence::PortableText 格式
    QString hotkeyImage;                                        // 图片翻译（原图擦除回填）

    bool hasBaiduConfig() const;
    bool hasDeeplConfig() const;
    bool hasBaiduPicConfig() const;
    bool deeplUseFreeApi() const;                               // Key 以 :fx 结尾 => 免费版接口

    static QString settingsFilePath();
    static AppConfig load();
    void save() const;
};
