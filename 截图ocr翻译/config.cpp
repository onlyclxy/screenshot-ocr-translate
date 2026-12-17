#include "stdafx.h"
#include "config.h"

bool AppConfig::hasBaiduConfig() const
{
    return !baiduApiKey.trimmed().isEmpty() && !baiduSecretKey.trimmed().isEmpty();
}

bool AppConfig::hasDeeplConfig() const
{
    return !deeplApiKey.trimmed().isEmpty();
}

bool AppConfig::hasBaiduPicConfig() const
{
    return !baiduPicAppId.trimmed().isEmpty() && !baiduPicToken.trimmed().isEmpty();
}

bool AppConfig::deeplUseFreeApi() const
{
    return deeplApiKey.trimmed().endsWith(QLatin1String(":fx"), Qt::CaseInsensitive);
}

QString AppConfig::settingsFilePath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/config.ini");
}

AppConfig AppConfig::load()
{
    AppConfig cfg;
    QSettings settings(settingsFilePath(), QSettings::IniFormat);
    settings.beginGroup(QStringLiteral("baidu"));
    cfg.baiduApiKey = settings.value(QStringLiteral("apiKey")).toString();
    cfg.baiduSecretKey = settings.value(QStringLiteral("secretKey")).toString();
    cfg.baiduOcrType = settings.value(QStringLiteral("ocrType"), cfg.baiduOcrType).toString();
    cfg.baiduLanguage = settings.value(QStringLiteral("language"), cfg.baiduLanguage).toString();
    settings.endGroup();

    settings.beginGroup(QStringLiteral("deepl"));
    cfg.deeplApiKey = settings.value(QStringLiteral("apiKey")).toString();
    cfg.deeplSourceLang = settings.value(QStringLiteral("sourceLang")).toString();
    cfg.deeplTargetLang = settings.value(QStringLiteral("targetLang"), cfg.deeplTargetLang).toString();
    settings.endGroup();

    settings.beginGroup(QStringLiteral("baiduPictrans"));
    cfg.baiduPicAppId = settings.value(QStringLiteral("appId")).toString();
    cfg.baiduPicToken = settings.value(QStringLiteral("apiKey")).toString();
    cfg.baiduPicSourceLang = settings.value(QStringLiteral("sourceLang"), cfg.baiduPicSourceLang).toString();
    cfg.baiduPicTargetLang = settings.value(QStringLiteral("targetLang"), cfg.baiduPicTargetLang).toString();
    cfg.baiduPicViewType = settings.value(QStringLiteral("viewType"), cfg.baiduPicViewType).toInt();
    settings.endGroup();

    // 注意：INI 格式下 [general] 是 QSettings 的保留段名（对应顶层键），不能用作分组名
    settings.beginGroup(QStringLiteral("shortcut"));
    cfg.hotkey = settings.value(QStringLiteral("hotkey")).toString();
    cfg.hotkeyImage = settings.value(QStringLiteral("hotkeyImage")).toString();
    settings.endGroup();
    return cfg;
}

void AppConfig::save() const
{
    QSettings settings(settingsFilePath(), QSettings::IniFormat);
    settings.beginGroup(QStringLiteral("baidu"));
    settings.setValue(QStringLiteral("apiKey"), baiduApiKey);
    settings.setValue(QStringLiteral("secretKey"), baiduSecretKey);
    settings.setValue(QStringLiteral("ocrType"), baiduOcrType);
    settings.setValue(QStringLiteral("language"), baiduLanguage);
    settings.endGroup();

    settings.beginGroup(QStringLiteral("deepl"));
    settings.setValue(QStringLiteral("apiKey"), deeplApiKey);
    settings.setValue(QStringLiteral("sourceLang"), deeplSourceLang);
    settings.setValue(QStringLiteral("targetLang"), deeplTargetLang);
    settings.endGroup();

    settings.beginGroup(QStringLiteral("baiduPictrans"));
    settings.setValue(QStringLiteral("appId"), baiduPicAppId);
    settings.setValue(QStringLiteral("apiKey"), baiduPicToken);
    settings.setValue(QStringLiteral("sourceLang"), baiduPicSourceLang);
    settings.setValue(QStringLiteral("targetLang"), baiduPicTargetLang);
    settings.setValue(QStringLiteral("viewType"), baiduPicViewType);
    settings.endGroup();

    settings.beginGroup(QStringLiteral("shortcut"));
    settings.setValue(QStringLiteral("hotkey"), hotkey);
    settings.setValue(QStringLiteral("hotkeyImage"), hotkeyImage);
    settings.endGroup();
    settings.sync();
}
