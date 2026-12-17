#include "stdafx.h"
#include "apiclient.h"

namespace {

QString networkErrorText(QNetworkReply* reply)
{
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    QString text = reply->errorString();
    if (status > 0)
        text = QStringLiteral("HTTP %1，%2").arg(status).arg(text);
    return text;
}

// 把截图编码成百度 OCR 需要的 base64（未 urlencode）。
// 百度要求：最长边 <= 8192，最短边 >= 15，base64 + urlencode 后不能过大。
QByteArray encodeImageForBaidu(QImage img, QString* error)
{
    img.setDevicePixelRatio(1.0);
    if (img.isNull()) {
        if (error) *error = QStringLiteral("截图内容为空");
        return {};
    }
    if (qMax(img.width(), img.height()) > 8192)
        img = img.scaled(8192, 8192, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (qMin(img.width(), img.height()) < 15) {
        if (error) *error = QStringLiteral("选区太小：百度 OCR 要求图片最短边不小于 15 像素，请重新框选更大的区域。");
        return {};
    }

    auto encode = [](const QImage& image, const char* format, int quality) {
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        if (!image.save(&buffer, format, quality))
            return QByteArray();
        return bytes;
    };

    const qint64 kMaxRawSize = 2500000; // urlencode 后还会膨胀，留足余量
    QByteArray raw = encode(img, "PNG", -1);
    if (raw.size() > kMaxRawSize)
        raw = encode(img, "JPEG", 92);
    while (raw.size() > kMaxRawSize && qMin(img.width(), img.height()) > 32) {
        img = img.scaled(qMax(1, img.width() * 3 / 4), qMax(1, img.height() * 3 / 4),
                         Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        raw = encode(img, "JPEG", 92);
    }
    if (raw.isEmpty()) {
        if (error) *error = QStringLiteral("图片编码失败");
        return {};
    }
    return raw.toBase64();
}

const char kPictransUrl[] = "https://fanyi-api.baidu.com/ait/api/picture/translate";

// 把截图编码成百度图片翻译 V2.0 需要的 base64（要求 Base64 后不超过 5M）
QByteArray encodeImageForPictrans(QImage img, QString* error)
{
    img.setDevicePixelRatio(1.0);
    if (img.isNull()) {
        if (error) *error = QStringLiteral("截图内容为空");
        return {};
    }
    auto encode = [](const QImage& image, const char* format, int quality) {
        QByteArray bytes;
        QBuffer buffer(&bytes);
        buffer.open(QIODevice::WriteOnly);
        if (!image.save(&buffer, format, quality))
            return QByteArray();
        return bytes;
    };
    const qint64 kMaxRawSize = 3300000; // base64 后约 4.4M，给 5M 上限留余量
    QByteArray raw = encode(img, "PNG", -1);
    if (raw.size() > kMaxRawSize)
        raw = encode(img, "JPEG", 92);
    while (raw.size() > kMaxRawSize && qMin(img.width(), img.height()) > 64) {
        img = img.scaled(qMax(1, img.width() * 3 / 4), qMax(1, img.height() * 3 / 4),
                         Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        raw = encode(img, "JPEG", 92);
    }
    if (raw.isEmpty()) {
        if (error) *error = QStringLiteral("图片编码失败");
        return {};
    }
    return raw.toBase64();
}

QJsonObject buildPictransPayload(const QString& appId, const QString& from, const QString& to,
                                 const QByteArray& base64, int paste, int viewType)
{
    QJsonObject payload;
    payload.insert(QStringLiteral("from"), from);
    payload.insert(QStringLiteral("to"), to);
    payload.insert(QStringLiteral("appid"), appId);
    payload.insert(QStringLiteral("content"), QString::fromLatin1(base64));
    payload.insert(QStringLiteral("paste"), paste);          // 1 = 整图贴合（原图擦除 + 译文回填）
    payload.insert(QStringLiteral("need_intervene"), 0);     // 不使用术语库干预
    payload.insert(QStringLiteral("view_type"), viewType);   // 0 = 通用擦除，1 = 高精擦除
    payload.insert(QStringLiteral("model_type"), QStringLiteral("nmt"));
    return payload;
}

QString describeBaiduPicError(int code, const QString& message)
{
    const QString lower = message.toLower();
    QString hint;
    switch (code) {
    case 53001: hint = QStringLiteral("服务器内部错误，请稍后重试"); break;
    case 54000: hint = QStringLiteral("必填参数为空"); break;
    case 54001:
        if (lower.contains(QLatin1String("empty")))
            hint = QStringLiteral("未填写 API Key（Token）");
        else
            hint = QStringLiteral("API Key（Token）无效，请到百度翻译开放平台控制台“API Key 管理”核对");
        break;
    case 54004: hint = QStringLiteral("账户余额不足，请前往百度翻译开放平台充值"); break;
    case 55001: hint = QStringLiteral("参数校验失败，请检查源语言 / 目标语言 / 擦除模式等设置"); break;
    case 55002: hint = QStringLiteral("Token 校验失败"); break;
    case 55003: hint = QStringLiteral("图片解析失败（未识别到文字，或图片内容过于模糊/复杂）"); break;
    case 55004: hint = QStringLiteral("图片翻译/贴合服务报错，请稍后重试"); break;
    case 55005: hint = QStringLiteral("图片超过大小上限（5M）"); break;
    case 55006: hint = QStringLiteral("图片翻译服务未开通或已停用，请到百度翻译开放平台控制台开通“图片翻译”服务"); break;
    case 55007: hint = QStringLiteral("签名校验失败"); break;
    case 59004: hint = QStringLiteral("请求过于频繁（QPS 超限），请稍后重试"); break;
    default: break;
    }
    if (hint.isEmpty())
        return QStringLiteral("百度图片翻译返回错误 %1：%2").arg(code).arg(message);
    return QStringLiteral("百度图片翻译错误 %1：%2（%3）").arg(code).arg(hint, message);
}

QString describeBaiduError(int code, const QString& message)
{
    QString hint;
    switch (code) {
    case 6:      hint = QStringLiteral("没有调用权限，请确认已开通文字识别服务并检查 Key 是否正确"); break;
    case 17:     hint = QStringLiteral("每日免费调用量已用尽"); break;
    case 18:     hint = QStringLiteral("请求过于频繁（QPS 超限），请稍后再试"); break;
    case 19:     hint = QStringLiteral("请求总量超限"); break;
    case 100:    hint = QStringLiteral("API Key 或 Secret Key 无效"); break;
    case 110:
    case 111:    hint = QStringLiteral("访问令牌失效"); break;
    case 216015: hint = QStringLiteral("参数错误"); break;
    case 216200: hint = QStringLiteral("图片为空"); break;
    case 216201: hint = QStringLiteral("图片格式错误"); break;
    case 216202: hint = QStringLiteral("图片大小错误"); break;
    case 216203: hint = QStringLiteral("图片编码失败或尺寸超限"); break;
    case 216300: hint = QStringLiteral("识别接口类型不匹配或未开通该版本"); break;
    case 282000: hint = QStringLiteral("服务端内部错误，请稍后重试"); break;
    case 282002: hint = QStringLiteral("请求参数缺失"); break;
    case 282003: hint = QStringLiteral("请求参数错误"); break;
    case 282110: hint = QStringLiteral("不支持的图片格式"); break;
    case 282810: hint = QStringLiteral("图像识别错误"); break;
    default: break;
    }
    if (hint.isEmpty())
        return QStringLiteral("百度 OCR 返回错误 %1：%2").arg(code).arg(message);
    return QStringLiteral("百度 OCR 错误 %1：%2（%3）").arg(code).arg(hint, message);
}

QString describeDeeplError(int status, const QString& apiMessage, const QString& fallback)
{
    QString hint;
    switch (status) {
    case 400: hint = QStringLiteral("请求参数错误"); break;
    case 403: hint = QStringLiteral("认证失败，请检查 DeepL API Key 是否正确"); break;
    case 404: hint = QStringLiteral("接口地址不存在，请检查 Key 是否与 Free/Pro 版本匹配"); break;
    case 413: hint = QStringLiteral("请求内容过大"); break;
    case 429: hint = QStringLiteral("请求过于频繁，请稍后再试"); break;
    case 456: hint = QStringLiteral("本月翻译额度已用尽"); break;
    case 500: hint = QStringLiteral("DeepL 服务器内部错误"); break;
    case 504: hint = QStringLiteral("DeepL 服务器响应超时"); break;
    default:  hint = fallback; break;
    }
    QString text = QStringLiteral("DeepL 错误");
    if (status > 0)
        text += QStringLiteral(" %1").arg(status);
    text += QStringLiteral("：%1").arg(hint);
    if (!apiMessage.isEmpty())
        text += QStringLiteral("（%1）").arg(apiMessage);
    return text;
}

} // namespace

ApiClient::ApiClient(QObject* parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
{
}

ApiClient::~ApiClient()
{
    cancel();
}

void ApiClient::cancel()
{
    ++m_generation;
    m_busy = false;
    if (m_reply) {
        QNetworkReply* reply = m_reply;
        m_reply = nullptr;
        reply->abort();
        reply->deleteLater();
    }
}

QString ApiClient::tokenOwner() const
{
    return m_config.baiduApiKey.trimmed() + QLatin1Char('|') + m_config.baiduSecretKey.trimmed();
}

bool ApiClient::hasValidToken() const
{
    return !m_accessToken.isEmpty() && m_tokenOwner == tokenOwner()
        && m_tokenExpiry > QDateTime::currentDateTime();
}

void ApiClient::fail(int generation, const QString& error)
{
    if (generation != m_generation)
        return;
    m_busy = false;
    emit finished(QString(), QString(), error);
}

void ApiClient::succeed(int generation, const QString& translatedText)
{
    if (generation != m_generation)
        return;
    m_busy = false;
    emit finished(m_sourceText, translatedText, QString());
}

void ApiClient::failPicture(int generation, const QString& error)
{
    if (generation != m_generation)
        return;
    m_busy = false;
    emit pictureFinished(QPixmap(), QString(), QString(), error);
}

void ApiClient::translatePicture(const QPixmap& image, const AppConfig& config)
{
    cancel();
    m_config = config;
    m_config.baiduPicAppId = config.baiduPicAppId.trimmed();
    m_config.baiduPicToken = config.baiduPicToken.trimmed();
    m_pixmap = image;

    const int generation = ++m_generation;
    m_busy = true;

    if (!m_config.hasBaiduPicConfig()) {
        failPicture(generation, QStringLiteral("尚未配置百度图片翻译 V2.0 的 APPID / API Key，请右键托盘图标打开“设置”进行配置。"));
        return;
    }
    if (image.isNull()) {
        failPicture(generation, QStringLiteral("截图内容为空"));
        return;
    }

    emit stageChanged(QStringLiteral("正在识别并翻译图片（原图擦除 + 译文回填）…"));
    requestPicture(generation);
}

void ApiClient::requestPicture(int generation)
{
    QString encodeError;
    const QByteArray base64 = encodeImageForPictrans(m_pixmap.toImage(), &encodeError);
    if (base64.isEmpty()) {
        failPicture(generation, encodeError.isEmpty() ? QStringLiteral("图片编码失败") : encodeError);
        return;
    }

    const QString from = m_config.baiduPicSourceLang.trimmed().isEmpty()
        ? QStringLiteral("auto") : m_config.baiduPicSourceLang.trimmed();
    const QString to = m_config.baiduPicTargetLang.trimmed().isEmpty()
        ? QStringLiteral("zh") : m_config.baiduPicTargetLang.trimmed();
    const QJsonObject payload = buildPictransPayload(m_config.baiduPicAppId, from, to, base64,
                                                     1, m_config.baiduPicViewType == 0 ? 0 : 1);

    QNetworkRequest req(QUrl(QString::fromLatin1(kPictransUrl)));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setRawHeader("Authorization", QByteArray("Bearer ") + m_config.baiduPicToken.toUtf8());
    req.setTransferTimeout(60000);

    QNetworkReply* reply = m_nam->post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation]() {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        if (m_reply == reply)
            m_reply = nullptr;

        const QByteArray data = reply->readAll();
        const QJsonObject obj = QJsonDocument::fromJson(data).object();
        if (obj.isEmpty()) {
            const QString reason = reply->error() != QNetworkReply::NoError
                ? networkErrorText(reply) : QStringLiteral("返回内容无法解析");
            failPicture(generation, QStringLiteral("百度图片翻译请求失败：%1").arg(reason));
            return;
        }
        if (obj.contains(QStringLiteral("error_code"))) {
            const int code = obj.value(QStringLiteral("error_code")).toVariant().toInt();
            if (code != 0) {
                failPicture(generation, describeBaiduPicError(code, obj.value(QStringLiteral("error_msg")).toString()));
                return;
            }
        }
        if (reply->error() != QNetworkReply::NoError) {
            failPicture(generation, QStringLiteral("百度图片翻译请求失败：%1").arg(networkErrorText(reply)));
            return;
        }

        QString src = obj.value(QStringLiteral("src")).toString();
        QString dst = obj.value(QStringLiteral("dst")).toString();
        if (src.trimmed().isEmpty() || dst.trimmed().isEmpty()) {
            QStringList srcLines;
            QStringList dstLines;
            const QJsonArray contents = obj.value(QStringLiteral("contents")).toArray();
            for (const QJsonValue& value : contents) {
                const QJsonObject item = value.toObject();
                const QString s = item.value(QStringLiteral("src")).toString().trimmed();
                const QString d = item.value(QStringLiteral("dst")).toString().trimmed();
                if (!s.isEmpty()) srcLines << s;
                if (!d.isEmpty()) dstLines << d;
            }
            if (src.trimmed().isEmpty()) src = srcLines.join(QLatin1Char('\n'));
            if (dst.trimmed().isEmpty()) dst = dstLines.join(QLatin1Char('\n'));
        }
        if (src.trimmed().isEmpty() && dst.trimmed().isEmpty()) {
            failPicture(generation, QStringLiteral("未识别到文字，请尝试重新框选更清晰、更大的区域。"));
            return;
        }

        const QByteArray imageBase64 = obj.value(QStringLiteral("paste_img")).toString().trimmed().toLatin1();
        if (imageBase64.isEmpty()) {
            failPicture(generation, QStringLiteral("百度图片翻译未返回贴合图片（paste_img 为空）"));
            return;
        }
        QImage translated;
        if (!translated.loadFromData(QByteArray::fromBase64(imageBase64))) {
            failPicture(generation, QStringLiteral("百度图片翻译返回的贴合图片无法解析"));
            return;
        }
        if (generation != m_generation)
            return;
        m_busy = false;
        emit pictureFinished(QPixmap::fromImage(translated), src, dst, QString());
    });
}

void ApiClient::translateImage(const QPixmap& image, const AppConfig& config)
{
    cancel();
    m_config = config;
    m_config.baiduApiKey = config.baiduApiKey.trimmed();
    m_config.baiduSecretKey = config.baiduSecretKey.trimmed();
    m_config.deeplApiKey = config.deeplApiKey.trimmed();
    m_pixmap = image;
    m_sourceText.clear();

    const int generation = ++m_generation;
    m_busy = true;

    if (!m_config.hasBaiduConfig()) {
        fail(generation, QStringLiteral("尚未配置百度 OCR 的 API Key / Secret Key，请右键托盘图标打开“设置”进行配置。"));
        return;
    }
    if (!config.hasDeeplConfig()) {
        fail(generation, QStringLiteral("尚未配置 DeepL API Key，请右键托盘图标打开“设置”进行配置。"));
        return;
    }
    if (image.isNull()) {
        fail(generation, QStringLiteral("截图内容为空"));
        return;
    }

    emit stageChanged(QStringLiteral("正在识别图片中的文字…"));
    if (hasValidToken())
        requestOcr(generation, true);
    else
        requestToken(generation, true);
}

void ApiClient::requestToken(int generation, bool allowOcrRetryOnInvalidToken)
{
    QNetworkRequest req(QUrl(QStringLiteral("https://aip.baidubce.com/oauth/2.0/token")));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    req.setTransferTimeout(15000);

    const QByteArray body = QByteArray("grant_type=client_credentials&client_id=")
        + m_config.baiduApiKey.toUtf8().toPercentEncoding()
        + "&client_secret=" + m_config.baiduSecretKey.toUtf8().toPercentEncoding();

    QNetworkReply* reply = m_nam->post(req, body);
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation, allowOcrRetryOnInvalidToken]() {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        if (m_reply == reply)
            m_reply = nullptr;

        const QByteArray data = reply->readAll();
        const QJsonObject obj = QJsonDocument::fromJson(data).object();
        const QString token = obj.value(QStringLiteral("access_token")).toString();
        if (token.isEmpty()) {
            if (obj.contains(QStringLiteral("error"))) {
                fail(generation, QStringLiteral("获取百度 OCR 访问令牌失败：%1（%2）")
                    .arg(obj.value(QStringLiteral("error_description")).toString(),
                         obj.value(QStringLiteral("error")).toString()));
            } else {
                fail(generation, QStringLiteral("获取百度 OCR 访问令牌失败：%1").arg(networkErrorText(reply)));
            }
            return;
        }
        m_accessToken = token;
        const int expiresIn = obj.value(QStringLiteral("expires_in")).toInt(2592000);
        m_tokenExpiry = QDateTime::currentDateTime().addSecs(qMax(60, expiresIn) - 120);
        m_tokenOwner = tokenOwner();
        requestOcr(generation, allowOcrRetryOnInvalidToken);
    });
}

void ApiClient::requestOcr(int generation, bool allowTokenRetry)
{
    QString encodeError;
    const QByteArray base64 = encodeImageForBaidu(m_pixmap.toImage(), &encodeError);
    if (base64.isEmpty()) {
        fail(generation, encodeError.isEmpty() ? QStringLiteral("图片编码失败") : encodeError);
        return;
    }

    const QString type = m_config.baiduOcrType == QLatin1String("general_basic")
        ? QStringLiteral("general_basic") : QStringLiteral("accurate_basic");
    const QUrl url(QStringLiteral("https://aip.baidubce.com/rest/2.0/ocr/v1/%1?access_token=%2")
        .arg(type, QString::fromLatin1(QUrl::toPercentEncoding(m_accessToken))));

    QByteArray body;
    body.reserve(base64.size() + base64.size() / 4 + 128);
    body += "image=";
    body += base64.toPercentEncoding();
    body += "&language_type=" + m_config.baiduLanguage.trimmed().toLatin1();
    body += "&detect_direction=true";

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    req.setTransferTimeout(30000);

    QNetworkReply* reply = m_nam->post(req, body);
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation, allowTokenRetry]() {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        if (m_reply == reply)
            m_reply = nullptr;

        const QByteArray data = reply->readAll();
        const QJsonObject obj = QJsonDocument::fromJson(data).object();

        if (obj.contains(QStringLiteral("error_code"))) {
            const int code = obj.value(QStringLiteral("error_code")).toInt();
            const QString message = obj.value(QStringLiteral("error_msg")).toString();
            if ((code == 110 || code == 111) && allowTokenRetry) {
                // access_token 失效：刷新一次后重试
                m_accessToken.clear();
                requestToken(generation, false);
                return;
            }
            fail(generation, describeBaiduError(code, message));
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            fail(generation, QStringLiteral("百度 OCR 请求失败：%1").arg(networkErrorText(reply)));
            return;
        }

        QStringList lines;
        const QJsonArray wordsResult = obj.value(QStringLiteral("words_result")).toArray();
        for (const QJsonValue& value : wordsResult) {
            const QString line = value.toObject().value(QStringLiteral("words")).toString().trimmed();
            if (!line.isEmpty())
                lines << line;
        }
        if (lines.isEmpty()) {
            fail(generation, QStringLiteral("未识别到文字，请尝试重新框选更清晰、更大的区域。"));
            return;
        }
        m_sourceText = lines.join(QLatin1Char('\n'));
        emit stageChanged(QStringLiteral("正在翻译…"));
        requestTranslate(generation);
    });
}

void ApiClient::requestTranslate(int generation)
{
    const QString apiKey = m_config.deeplApiKey;
    const bool freeApi = m_config.deeplUseFreeApi();
    const QUrl url(freeApi ? QStringLiteral("https://api-free.deepl.com/v2/translate")
                           : QStringLiteral("https://api.deepl.com/v2/translate"));

    QJsonObject payload;
    QJsonArray texts;
    texts.append(m_sourceText);
    payload.insert(QStringLiteral("text"), texts);
    const QString target = m_config.deeplTargetLang.trimmed().isEmpty()
        ? QStringLiteral("ZH") : m_config.deeplTargetLang.trimmed();
    payload.insert(QStringLiteral("target_lang"), target);
    if (!m_config.deeplSourceLang.trimmed().isEmpty())
        payload.insert(QStringLiteral("source_lang"), m_config.deeplSourceLang.trimmed());

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setRawHeader("Authorization", QByteArray("DeepL-Auth-Key ") + apiKey.toUtf8());
    req.setTransferTimeout(30000);

    QNetworkReply* reply = m_nam->post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation]() {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        if (m_reply == reply)
            m_reply = nullptr;

        const QByteArray data = reply->readAll();
        const QJsonObject obj = QJsonDocument::fromJson(data).object();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        if (reply->error() != QNetworkReply::NoError) {
            fail(generation, describeDeeplError(status, obj.value(QStringLiteral("message")).toString(),
                                                networkErrorText(reply)));
            return;
        }

        QString translated;
        const QJsonArray translations = obj.value(QStringLiteral("translations")).toArray();
        for (const QJsonValue& value : translations)
            translated += value.toObject().value(QStringLiteral("text")).toString();
        if (translated.isEmpty()) {
            fail(generation, QStringLiteral("DeepL 返回了空的翻译结果"));
            return;
        }
        succeed(generation, translated);
    });
}

void ApiClient::testBaidu(const AppConfig& config, QObject* context,
                          std::function<void(bool ok, const QString& message)> callback)
{
    auto* nam = new QNetworkAccessManager(context);
    QNetworkRequest req(QUrl(QStringLiteral("https://aip.baidubce.com/oauth/2.0/token")));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    req.setTransferTimeout(15000);
    const QByteArray body = QByteArray("grant_type=client_credentials&client_id=")
        + config.baiduApiKey.trimmed().toUtf8().toPercentEncoding()
        + "&client_secret=" + config.baiduSecretKey.trimmed().toUtf8().toPercentEncoding();
    QNetworkReply* reply = nam->post(req, body);
    QPointer<QObject> guard(context);
    QObject::connect(reply, &QNetworkReply::finished, context, [reply, nam, guard, callback]() {
        reply->deleteLater();
        nam->deleteLater();
        if (!guard)
            return;
        const QByteArray data = reply->readAll();
        const QJsonObject obj = QJsonDocument::fromJson(data).object();
        if (obj.contains(QStringLiteral("access_token"))) {
            callback(true, QStringLiteral("鉴权成功"));
        } else if (obj.contains(QStringLiteral("error"))) {
            callback(false, QStringLiteral("鉴权失败：%1（%2）")
                .arg(obj.value(QStringLiteral("error_description")).toString(),
                     obj.value(QStringLiteral("error")).toString()));
        } else {
            callback(false, QStringLiteral("请求失败：%1").arg(networkErrorText(reply)));
        }
    });
}

void ApiClient::testDeepl(const AppConfig& config, QObject* context,
                          std::function<void(bool ok, const QString& message)> callback)
{
    auto* nam = new QNetworkAccessManager(context);
    const AppConfig cfg = config;
    const bool freeApi = cfg.deeplUseFreeApi();
    QNetworkRequest req(QUrl(freeApi ? QStringLiteral("https://api-free.deepl.com/v2/usage")
                                     : QStringLiteral("https://api.deepl.com/v2/usage")));
    req.setRawHeader("Authorization", QByteArray("DeepL-Auth-Key ") + cfg.deeplApiKey.trimmed().toUtf8());
    req.setTransferTimeout(15000);
    QNetworkReply* reply = nam->get(req);
    QPointer<QObject> guard(context);
    QObject::connect(reply, &QNetworkReply::finished, context, [reply, nam, guard, callback, freeApi]() {
        reply->deleteLater();
        nam->deleteLater();
        if (!guard)
            return;
        const QByteArray data = reply->readAll();
        const QJsonObject obj = QJsonDocument::fromJson(data).object();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() == QNetworkReply::NoError && obj.contains(QStringLiteral("character_count"))) {
            const qlonglong used = obj.value(QStringLiteral("character_count")).toVariant().toLongLong();
            const qlonglong limit = obj.value(QStringLiteral("character_limit")).toVariant().toLongLong();
            callback(true, QStringLiteral("连接成功（%1 版），本月已用 %2 / %3 字符")
                .arg(freeApi ? QStringLiteral("Free") : QStringLiteral("Pro"))
                .arg(used).arg(limit));
        } else {
            callback(false, describeDeeplError(status, obj.value(QStringLiteral("message")).toString(),
                                               networkErrorText(reply)));
        }
    });
}

void ApiClient::testBaiduPicTrans(const AppConfig& config, QObject* context,
                                  std::function<void(bool ok, const QString& message)> callback)
{
    auto* nam = new QNetworkAccessManager(context);

    // 生成一张带文字的小图做一次最小化真实调用（paste=0 只需文字结果，响应最小）
    QImage sample(200, 56, QImage::Format_RGB32);
    sample.fill(Qt::white);
    {
        QPainter painter(&sample);
        painter.setPen(Qt::black);
        QFont font(QStringLiteral("Microsoft YaHei"));
        font.setPixelSize(22);
        painter.setFont(font);
        painter.drawText(sample.rect(), Qt::AlignCenter, QStringLiteral("Hello 你好"));
    }
    QByteArray png;
    {
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        sample.save(&buffer, "PNG");
    }
    const QByteArray base64 = png.toBase64();

    const AppConfig cfg = config;
    const QString from = cfg.baiduPicSourceLang.trimmed().isEmpty() ? QStringLiteral("auto") : cfg.baiduPicSourceLang.trimmed();
    const QString to = cfg.baiduPicTargetLang.trimmed().isEmpty() ? QStringLiteral("zh") : cfg.baiduPicTargetLang.trimmed();
    const QJsonObject payload = buildPictransPayload(cfg.baiduPicAppId.trimmed(), from, to, base64, 0, 1);

    QNetworkRequest req(QUrl(QString::fromLatin1(kPictransUrl)));
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setRawHeader("Authorization", QByteArray("Bearer ") + cfg.baiduPicToken.trimmed().toUtf8());
    req.setTransferTimeout(30000);
    QNetworkReply* reply = nam->post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    QPointer<QObject> guard(context);
    QObject::connect(reply, &QNetworkReply::finished, context, [reply, nam, guard, callback]() {
        reply->deleteLater();
        nam->deleteLater();
        if (!guard)
            return;
        const QByteArray data = reply->readAll();
        const QJsonObject obj = QJsonDocument::fromJson(data).object();
        if (obj.isEmpty()) {
            callback(false, QStringLiteral("请求失败：%1").arg(networkErrorText(reply)));
            return;
        }
        if (obj.contains(QStringLiteral("error_code"))) {
            const int code = obj.value(QStringLiteral("error_code")).toVariant().toInt();
            if (code != 0) {
                callback(false, describeBaiduPicError(code, obj.value(QStringLiteral("error_msg")).toString()));
                return;
            }
        }
        QString text = obj.value(QStringLiteral("dst")).toString().trimmed();
        if (text.isEmpty())
            text = obj.value(QStringLiteral("src")).toString().trimmed();
        if (text.isEmpty()) {
            callback(true, QStringLiteral("连接成功（鉴权与接口正常）"));
        } else {
            callback(true, QStringLiteral("连接成功，测试译文：%1").arg(text.left(40)));
        }
    });
}
