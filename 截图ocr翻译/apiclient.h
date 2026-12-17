#pragma once

#include <QObject>
#include <QPixmap>
#include <QPointer>
#include <QNetworkReply>
#include <QDateTime>
#include <functional>

#include "config.h"

class QNetworkAccessManager;

// 网络能力：
//  1) 文字翻译流水线：百度 OCR（图片转文字） + DeepL（翻译） -> finished
//  2) 图片翻译流水线：百度图片翻译 V2.0（原图擦除 + 译文回填） -> pictureFinished
class ApiClient : public QObject
{
    Q_OBJECT
public:
    explicit ApiClient(QObject* parent = nullptr);
    ~ApiClient() override;

    // 开始一次“识别 + 翻译”，结果通过 finished 信号返回
    void translateImage(const QPixmap& image, const AppConfig& config);
    // 开始一次“原图擦除 + 译文回填”，结果通过 pictureFinished 信号返回
    void translatePicture(const QPixmap& image, const AppConfig& config);
    void cancel();
    bool isBusy() const { return m_busy; }

    // 设置窗口中的连通性测试
    static void testBaidu(const AppConfig& config, QObject* context,
                          std::function<void(bool ok, const QString& message)> callback);
    static void testDeepl(const AppConfig& config, QObject* context,
                          std::function<void(bool ok, const QString& message)> callback);
    static void testBaiduPicTrans(const AppConfig& config, QObject* context,
                                  std::function<void(bool ok, const QString& message)> callback);

signals:
    void stageChanged(const QString& stage);
    void finished(const QString& sourceText, const QString& translatedText, const QString& error);
    void pictureFinished(const QPixmap& translatedImage, const QString& sourceText,
                         const QString& translatedText, const QString& error);

private:
    void requestToken(int generation, bool allowOcrRetryOnInvalidToken);
    void requestOcr(int generation, bool allowTokenRetry);
    void requestTranslate(int generation);
    void fail(int generation, const QString& error);
    void succeed(int generation, const QString& translatedText);
    void requestPicture(int generation);
    void failPicture(int generation, const QString& error);
    bool hasValidToken() const;
    QString tokenOwner() const;

    QNetworkAccessManager* m_nam = nullptr;
    QPointer<QNetworkReply> m_reply;
    int m_generation = 0;
    bool m_busy = false;
    AppConfig m_config;
    QPixmap m_pixmap;
    QString m_sourceText;

    // 百度 access_token 内存缓存（有效期 30 天）
    QString m_accessToken;
    QDateTime m_tokenExpiry;
    QString m_tokenOwner;
};
