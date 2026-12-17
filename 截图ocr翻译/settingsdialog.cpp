#include "stdafx.h"
#include "settingsdialog.h"
#include "apiclient.h"

namespace {

const char* kColorInfo = "#2563eb";
const char* kColorOk = "#15803d";
const char* kColorError = "#dc2626";

// ------------------------- 样式表 -------------------------
QString dialogStyleSheet()
{
    return QString::fromLatin1(R"QSS(
QDialog { background: #f3f5f9; }
QWidget#contentWidget { background: transparent; }
QFrame#footerWidget { background: #ffffff; border-top: 1px solid #e2e8f0; }
QScrollArea { background: transparent; border: none; }

QLabel#pageTitle { font-size: 20px; font-weight: 700; color: #0f172a; }
QLabel#pageSubtitle { font-size: 12px; color: #64748b; }

QFrame#card { background: #ffffff; border: 1px solid #e2e8f0; border-radius: 12px; }
QLabel#cardTitle { font-size: 15px; font-weight: 700; color: #0f172a; }
QLabel#badge { background: #e8f1ff; color: #2563eb; border-radius: 9px; padding: 2px 9px; font-size: 11px; font-weight: 600; }
QLabel#badgePic { background: #e6f7ef; color: #047857; border-radius: 9px; padding: 2px 9px; font-size: 11px; font-weight: 600; }
QLabel#badgeDe { background: #f1e9ff; color: #7e22ce; border-radius: 9px; padding: 2px 9px; font-size: 11px; font-weight: 600; }
QLabel#cardDesc { font-size: 12px; color: #475569; }
QLabel#steps { font-size: 12px; color: #475569; background: #f8fafc; border: 1px solid #eef2f7; border-radius: 8px; padding: 9px 12px; }
QLabel#links { font-size: 12px; }
QLabel#fieldLabel { font-size: 13px; color: #334155; }
QLabel#statusLabel { font-size: 12px; }
QLabel#footerHint { font-size: 11px; color: #94a3b8; }

QLineEdit, QComboBox {
    background: #ffffff; border: 1px solid #cfd8e3; border-radius: 7px;
    padding: 6px 10px; min-height: 20px; color: #0f172a; font-size: 13px;
    selection-background-color: #bfdbfe; selection-color: #0f172a;
}
QLineEdit:hover, QComboBox:hover { border-color: #9fb3cc; }
QLineEdit:focus, QComboBox:focus { border: 1px solid #2563eb; }
QLineEdit:disabled, QComboBox:disabled { background: #f1f5f9; color: #94a3b8; }
QComboBox QAbstractItemView {
    background: #ffffff; border: 1px solid #cfd8e3; outline: none;
    selection-background-color: #e0ecff; selection-color: #0f172a;
}

QPushButton#primaryBtn {
    background: #2563eb; color: #ffffff; border: none; border-radius: 7px;
    padding: 7px 26px; font-size: 13px; font-weight: 600;
}
QPushButton#primaryBtn:hover { background: #1d4ed8; }
QPushButton#primaryBtn:pressed { background: #1e40af; }
QPushButton#secondaryBtn {
    background: #ffffff; color: #334155; border: 1px solid #cfd8e3; border-radius: 7px;
    padding: 7px 22px; font-size: 13px;
}
QPushButton#secondaryBtn:hover { background: #f1f5f9; }
QPushButton#accentBtn {
    background: #ffffff; color: #2563eb; border: 1px solid #93c5fd; border-radius: 7px;
    padding: 5px 14px; font-size: 12px; font-weight: 600;
}
QPushButton#accentBtn:hover { background: #eff6ff; border-color: #2563eb; }
QPushButton#accentBtn:disabled { color: #93c5fd; background: #f8fafc; }
QPushButton#ghostBtn {
    background: #ffffff; color: #475569; border: 1px solid #cfd8e3; border-radius: 7px;
    padding: 5px 14px; font-size: 12px;
}
QPushButton#ghostBtn:hover { background: #f1f5f9; }

QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: #cbd5e1; border-radius: 4px; min-height: 32px; }
QScrollBar::handle:vertical:hover { background: #94a3b8; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
)QSS");
}

// ------------------------- 小眼睛图标 -------------------------
QPixmap makeEyePixmap(int size, bool slashed)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    const qreal s = size;
    const QColor color(0x64, 0x74, 0x8b);
    QPen pen(color, qMax(1.4, s * 0.075));
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    QPainterPath eye;
    eye.moveTo(s * 0.08, s * 0.50);
    eye.quadTo(s * 0.50, s * 0.08, s * 0.92, s * 0.50);
    eye.quadTo(s * 0.50, s * 0.92, s * 0.08, s * 0.50);
    p.drawPath(eye);

    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawEllipse(QPointF(s * 0.50, s * 0.50), s * 0.145, s * 0.145);

    if (slashed) {
        p.setBrush(Qt::NoBrush);
        p.setPen(pen);
        p.drawLine(QPointF(s * 0.14, s * 0.86), QPointF(s * 0.86, s * 0.14));
    }
    return pm;
}

QIcon makeEyeIcon(bool slashed)
{
    QIcon icon;
    icon.addPixmap(makeEyePixmap(18, slashed));
    icon.addPixmap(makeEyePixmap(36, slashed));
    return icon;
}

// ------------------------- 布局辅助 -------------------------
void selectComboData(QComboBox* combo, const QString& value)
{
    int index = combo->findData(value);
    if (index < 0 && !value.isEmpty()) {
        // 配置里出现了列表外的值（例如手动改过配置文件），保留它
        combo->addItem(value, value);
        index = combo->findData(value);
    }
    combo->setCurrentIndex(index >= 0 ? index : 0);
}

// 百度图片翻译 V2.0 支持的语种代码（与 DeepL 的代码不同）
void addPictransLanguages(QComboBox* combo, bool includeAuto)
{
    if (includeAuto)
        combo->addItem(QStringLiteral("自动检测"), QStringLiteral("auto"));
    combo->addItem(QStringLiteral("中文"), QStringLiteral("zh"));
    combo->addItem(QStringLiteral("英语"), QStringLiteral("en"));
    combo->addItem(QStringLiteral("日语"), QStringLiteral("jp"));
    combo->addItem(QStringLiteral("韩语"), QStringLiteral("kor"));
    combo->addItem(QStringLiteral("法语"), QStringLiteral("fra"));
    combo->addItem(QStringLiteral("西班牙语"), QStringLiteral("spa"));
    combo->addItem(QStringLiteral("俄语"), QStringLiteral("ru"));
    combo->addItem(QStringLiteral("葡萄牙语"), QStringLiteral("pt"));
    combo->addItem(QStringLiteral("德语"), QStringLiteral("de"));
    combo->addItem(QStringLiteral("意大利语"), QStringLiteral("it"));
    combo->addItem(QStringLiteral("丹麦语"), QStringLiteral("dan"));
    combo->addItem(QStringLiteral("荷兰语"), QStringLiteral("nl"));
    combo->addItem(QStringLiteral("马来语"), QStringLiteral("may"));
    combo->addItem(QStringLiteral("瑞典语"), QStringLiteral("swe"));
    combo->addItem(QStringLiteral("印尼语"), QStringLiteral("id"));
    combo->addItem(QStringLiteral("波兰语"), QStringLiteral("pl"));
    combo->addItem(QStringLiteral("罗马尼亚语"), QStringLiteral("rom"));
    combo->addItem(QStringLiteral("土耳其语"), QStringLiteral("tr"));
    combo->addItem(QStringLiteral("希腊语"), QStringLiteral("el"));
    combo->addItem(QStringLiteral("匈牙利语"), QStringLiteral("hu"));
}

QString portableKeyText(const QKeySequenceEdit* edit)
{
    QKeySequence seq = edit->keySequence();
    if (seq.count() > 1)
        seq = QKeySequence(seq[0].toCombined());
    return seq.isEmpty() ? QString() : seq.toString(QKeySequence::PortableText);
}

QFrame* makeCard(QWidget* parent, QVBoxLayout** body)
{
    auto* card = new QFrame(parent);
    card->setObjectName(QStringLiteral("card"));
    auto* v = new QVBoxLayout(card);
    v->setContentsMargins(18, 14, 18, 16);
    v->setSpacing(10);
    *body = v;
    return card;
}

QHBoxLayout* makeCardHeader(QWidget* card, const QString& title, const QString& badgeText, const QString& badgeObjectName)
{
    auto* head = new QHBoxLayout();
    head->setSpacing(8);
    auto* titleLabel = new QLabel(title, card);
    titleLabel->setObjectName(QStringLiteral("cardTitle"));
    head->addWidget(titleLabel);
    if (!badgeText.isEmpty()) {
        auto* badge = new QLabel(badgeText, card);
        badge->setObjectName(badgeObjectName);
        head->addWidget(badge);
    }
    head->addStretch(1);
    return head;
}

QLabel* makeFieldLabel(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("fieldLabel"));
    label->setMinimumWidth(84);
    return label;
}

QLabel* makeDescLabel(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("cardDesc"));
    label->setWordWrap(true);
    return label;
}

QLabel* makeStepsLabel(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setObjectName(QStringLiteral("steps"));
    label->setWordWrap(true);
    return label;
}

// 蓝色可点击链接，点击后用系统默认浏览器打开
QLabel* makeLinksLabel(QWidget* parent, const QList<QPair<QString, QString>>& links)
{
    QString html;
    for (const auto& link : links) {
        if (!html.isEmpty())
            html += QStringLiteral("&nbsp;&nbsp;&nbsp;&nbsp;");
        html += QStringLiteral("<a href=\"%1\" style=\"color:#2563eb; text-decoration:none;\">%2 →</a>")
            .arg(link.first.toHtmlEscaped(), link.second.toHtmlEscaped());
    }
    auto* label = new QLabel(html, parent);
    label->setObjectName(QStringLiteral("links"));
    label->setTextFormat(Qt::RichText);
    label->setTextInteractionFlags(Qt::LinksAccessibleByMouse);
    label->setOpenExternalLinks(true);
    label->setWordWrap(true);
    return label;
}

QGridLayout* makeFormGrid()
{
    auto* grid = new QGridLayout();
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(9);
    grid->setColumnStretch(1, 1);
    return grid;
}

} // namespace

SettingsDialog::SettingsDialog(const AppConfig& config, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("设置 - 截图 OCR 翻译"));
    setModal(true);
    buildUi();
    applyConfig(config);

    const int availHeight = screen() ? screen()->availableGeometry().height() : 900;
    setMinimumSize(660, 480);
    resize(760, qMin(920, qMax(520, availHeight - 80)));
}

void SettingsDialog::buildUi()
{
    setStyleSheet(dialogStyleSheet());

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // 顶部标题区
    auto* header = new QWidget(this);
    auto* hv = new QVBoxLayout(header);
    hv->setContentsMargins(22, 16, 22, 12);
    hv->setSpacing(4);
    auto* title = new QLabel(QStringLiteral("设置"), header);
    title->setObjectName(QStringLiteral("pageTitle"));
    hv->addWidget(title);
    auto* subtitle = new QLabel(
        QStringLiteral("配置各服务的凭据与全局快捷键。每个卡片里都有获取步骤和蓝色链接，点击即可打开对应网站。所有配置仅保存在本机。"),
        header);
    subtitle->setObjectName(QStringLiteral("pageSubtitle"));
    subtitle->setWordWrap(true);
    hv->addWidget(subtitle);
    root->addWidget(header);

    // 中部滚动卡片区（百度的两项在最上面）
    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* content = new QWidget(scroll);
    content->setObjectName(QStringLiteral("contentWidget"));
    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(18, 2, 18, 14);
    contentLayout->setSpacing(14);
    contentLayout->addWidget(buildBaiduCard());
    contentLayout->addWidget(buildBaiduPicCard());
    contentLayout->addWidget(buildDeeplCard());
    contentLayout->addWidget(buildHotkeyCard());
    contentLayout->addStretch(1);
    scroll->setWidget(content);
    root->addWidget(scroll, 1);

    // 底部操作区
    auto* footer = new QFrame(this);
    footer->setObjectName(QStringLiteral("footerWidget"));
    auto* fh = new QHBoxLayout(footer);
    fh->setContentsMargins(22, 12, 22, 14);
    fh->setSpacing(10);

    auto* pathHint = new QLabel(QStringLiteral("配置文件：%1").arg(QDir::toNativeSeparators(AppConfig::settingsFilePath())), footer);
    pathHint->setObjectName(QStringLiteral("footerHint"));
    pathHint->setTextInteractionFlags(Qt::TextSelectableByMouse);
    pathHint->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    pathHint->setToolTip(pathHint->text());
    fh->addWidget(pathHint, 1);

    auto* cancelBtn = new QPushButton(QStringLiteral("取消"), footer);
    cancelBtn->setObjectName(QStringLiteral("secondaryBtn"));
    cancelBtn->setCursor(Qt::PointingHandCursor);
    auto* saveBtn = new QPushButton(QStringLiteral("保存"), footer);
    saveBtn->setObjectName(QStringLiteral("primaryBtn"));
    saveBtn->setCursor(Qt::PointingHandCursor);
    saveBtn->setDefault(true);
    fh->addWidget(cancelBtn);
    fh->addWidget(saveBtn);
    root->addWidget(footer);

    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(saveBtn, &QPushButton::clicked, this, &QDialog::accept);
}

void SettingsDialog::addPasswordToggle(QLineEdit* edit)
{
    edit->setEchoMode(QLineEdit::Password);
    QAction* toggle = edit->addAction(makeEyeIcon(false), QLineEdit::TrailingPosition);
    toggle->setToolTip(QStringLiteral("点击显示 / 隐藏"));
    connect(toggle, &QAction::triggered, this, [edit, toggle]() {
        const bool wasHidden = edit->echoMode() == QLineEdit::Password;
        edit->setEchoMode(wasHidden ? QLineEdit::Normal : QLineEdit::Password);
        // 显示明文后图标变为“划线眼睛”，再点一次重新隐藏
        toggle->setIcon(makeEyeIcon(wasHidden));
    });
}

// ============================ 百度 OCR ============================
QWidget* SettingsDialog::buildBaiduCard()
{
    QVBoxLayout* body = nullptr;
    QFrame* card = makeCard(this, &body);
    body->addLayout(makeCardHeader(card, QStringLiteral("百度 OCR（图片转文字）"),
                                   QStringLiteral("文字翻译 · 第 1 步"), QStringLiteral("badge")));
    body->addWidget(makeDescLabel(
        QStringLiteral("用于托盘的“截图翻译（文字）”：先把截图里的文字识别出来，再交给下方 DeepL 翻译成目标语言。也用于设置窗口里的“测试连接”。"),
        card));
    body->addWidget(makeStepsLabel(
        QStringLiteral("获取步骤：\n"
                       "① 点击下方“文字识别控制台”并登录百度智能云（首次使用需完成实名认证）；\n"
                       "② 进入「文字识别 → 应用列表」，创建应用（或选择已有应用）；\n"
                       "③ 在应用列表里复制 API Key 和 Secret Key，粘贴到下面。"),
        card));
    body->addWidget(makeLinksLabel(card, {
        { QStringLiteral("https://console.bce.baidu.com/ai/#/ai/ocr/app/list"), QStringLiteral("打开文字识别控制台（应用列表）") },
        { QStringLiteral("https://cloud.baidu.com/product/ocr.html"), QStringLiteral("领取免费资源 / 产品页") },
        { QStringLiteral("https://ai.baidu.com/ai-doc/OCR/"), QStringLiteral("识别 API 文档") },
    }));

    auto* grid = makeFormGrid();
    m_baiduKey = new QLineEdit(card);
    m_baiduKey->setPlaceholderText(QStringLiteral("百度智能云“文字识别”应用的 API Key"));
    addPasswordToggle(m_baiduKey);
    m_baiduSecret = new QLineEdit(card);
    m_baiduSecret->setPlaceholderText(QStringLiteral("百度智能云“文字识别”应用的 Secret Key"));
    addPasswordToggle(m_baiduSecret);

    m_baiduType = new QComboBox(card);
    m_baiduType->addItem(QStringLiteral("高精度版（accurate_basic，识别更准，推荐）"), QStringLiteral("accurate_basic"));
    m_baiduType->addItem(QStringLiteral("标准版（general_basic，免费额度更多）"), QStringLiteral("general_basic"));

    m_baiduLang = new QComboBox(card);
    m_baiduLang->addItem(QStringLiteral("自动检测"), QStringLiteral("auto_detect"));
    m_baiduLang->addItem(QStringLiteral("中英文混排"), QStringLiteral("CHN_ENG"));
    m_baiduLang->addItem(QStringLiteral("英文"), QStringLiteral("ENG"));
    m_baiduLang->addItem(QStringLiteral("日文"), QStringLiteral("JAP"));
    m_baiduLang->addItem(QStringLiteral("韩文"), QStringLiteral("KOR"));
    m_baiduLang->addItem(QStringLiteral("法文"), QStringLiteral("FRE"));
    m_baiduLang->addItem(QStringLiteral("德文"), QStringLiteral("GER"));
    m_baiduLang->addItem(QStringLiteral("西班牙文"), QStringLiteral("SPA"));
    m_baiduLang->addItem(QStringLiteral("俄文"), QStringLiteral("RUS"));
    m_baiduLang->addItem(QStringLiteral("葡萄牙文"), QStringLiteral("POR"));
    m_baiduLang->addItem(QStringLiteral("意大利文"), QStringLiteral("ITA"));
    m_baiduLang->addItem(QStringLiteral("繁体中文"), QStringLiteral("CHT"));

    int row = 0;
    grid->addWidget(makeFieldLabel(QStringLiteral("API Key"), card), row, 0);
    grid->addWidget(m_baiduKey, row++, 1);
    grid->addWidget(makeFieldLabel(QStringLiteral("Secret Key"), card), row, 0);
    grid->addWidget(m_baiduSecret, row++, 1);
    grid->addWidget(makeFieldLabel(QStringLiteral("识别接口"), card), row, 0);
    grid->addWidget(m_baiduType, row++, 1);
    grid->addWidget(makeFieldLabel(QStringLiteral("识别语言"), card), row, 0);
    grid->addWidget(m_baiduLang, row++, 1);
    body->addLayout(grid);

    auto* testRow = new QHBoxLayout();
    testRow->setSpacing(10);
    m_baiduTestBtn = new QPushButton(QStringLiteral("测试连接"), card);
    m_baiduTestBtn->setObjectName(QStringLiteral("accentBtn"));
    m_baiduTestBtn->setCursor(Qt::PointingHandCursor);
    m_baiduStatus = new QLabel(card);
    m_baiduStatus->setObjectName(QStringLiteral("statusLabel"));
    m_baiduStatus->setWordWrap(true);
    m_baiduStatus->setVisible(false);
    testRow->addWidget(m_baiduTestBtn);
    testRow->addWidget(m_baiduStatus, 1);
    body->addLayout(testRow);

    connect(m_baiduTestBtn, &QPushButton::clicked, this, &SettingsDialog::testBaidu);
    return card;
}

// ============================ 百度图片翻译 V2.0 ============================
QWidget* SettingsDialog::buildBaiduPicCard()
{
    QVBoxLayout* body = nullptr;
    QFrame* card = makeCard(this, &body);
    body->addLayout(makeCardHeader(card, QStringLiteral("百度图片翻译 V2.0（原图擦除 + 译文回填）"),
                                   QStringLiteral("图片翻译 · 原图擦除回填"), QStringLiteral("badgePic")));
    body->addWidget(makeDescLabel(
        QStringLiteral("用于托盘的“截图图片翻译（原图擦除回填）”：把截图发给百度，百度识别文字、擦除原文并把译文按原版式填回图片，结果直接覆盖显示在截图原位置。"
                       "每月有 1000 次免费额度。"),
        card));
    body->addWidget(makeStepsLabel(
        QStringLiteral("获取步骤：\n"
                       "① 点击下方“百度翻译开放平台”登录并开通「图片翻译」服务；\n"
                       "② 进入「管理控制台 → API Key 管理」，创建一个 API Key 并复制；\n"
                       "③ 在「管理控制台 → 开发者信息」复制 APPID，把两项分别粘贴到下面。\n"
                       "注意：这组 APPID / API Key 来自百度翻译开放平台，和上面百度智能云的 Key 不是同一套。"),
        card));
    body->addWidget(makeLinksLabel(card, {
        { QStringLiteral("https://fanyi-api.baidu.com/product/23"), QStringLiteral("开通图片翻译服务（产品页）") },
        { QStringLiteral("https://fanyi-api.baidu.com/manage/apiKey"), QStringLiteral("管理控制台 · API Key 管理") },
        { QStringLiteral("https://fanyi-api.baidu.com/manage/developer"), QStringLiteral("查看 APPID（开发者信息）") },
        { QStringLiteral("https://fanyi-api.baidu.com/product/233"), QStringLiteral("接入文档") },
    }));

    auto* grid = makeFormGrid();
    m_picAppId = new QLineEdit(card);
    m_picAppId->setPlaceholderText(QStringLiteral("百度翻译开放平台「开发者信息」里的 APPID（纯数字）"));
    m_picToken = new QLineEdit(card);
    m_picToken->setPlaceholderText(QStringLiteral("「API Key 管理」里创建的 API Key"));
    addPasswordToggle(m_picToken);

    m_picViewType = new QComboBox(card);
    m_picViewType->addItem(QStringLiteral("高精擦除（效果更好，耗时略长，推荐）"), 1);
    m_picViewType->addItem(QStringLiteral("通用擦除（速度更快）"), 0);

    m_picSource = new QComboBox(card);
    addPictransLanguages(m_picSource, true);
    m_picTarget = new QComboBox(card);
    addPictransLanguages(m_picTarget, false);

    int row = 0;
    grid->addWidget(makeFieldLabel(QStringLiteral("APPID"), card), row, 0);
    grid->addWidget(m_picAppId, row++, 1);
    grid->addWidget(makeFieldLabel(QStringLiteral("API Key"), card), row, 0);
    grid->addWidget(m_picToken, row++, 1);
    grid->addWidget(makeFieldLabel(QStringLiteral("擦除模式"), card), row, 0);
    grid->addWidget(m_picViewType, row++, 1);
    grid->addWidget(makeFieldLabel(QStringLiteral("源语言"), card), row, 0);
    grid->addWidget(m_picSource, row++, 1);
    grid->addWidget(makeFieldLabel(QStringLiteral("目标语言"), card), row, 0);
    grid->addWidget(m_picTarget, row++, 1);
    body->addLayout(grid);

    auto* testRow = new QHBoxLayout();
    testRow->setSpacing(10);
    m_picTestBtn = new QPushButton(QStringLiteral("测试连接"), card);
    m_picTestBtn->setObjectName(QStringLiteral("accentBtn"));
    m_picTestBtn->setCursor(Qt::PointingHandCursor);
    m_picTestBtn->setToolTip(QStringLiteral("会生成一张带文字的小图做一次真实的图片翻译调用，消耗 1 次额度"));
    m_picStatus = new QLabel(card);
    m_picStatus->setObjectName(QStringLiteral("statusLabel"));
    m_picStatus->setWordWrap(true);
    m_picStatus->setVisible(false);
    testRow->addWidget(m_picTestBtn);
    testRow->addWidget(m_picStatus, 1);
    body->addLayout(testRow);

    connect(m_picTestBtn, &QPushButton::clicked, this, &SettingsDialog::testBaiduPic);
    return card;
}

// ============================ DeepL ============================
QWidget* SettingsDialog::buildDeeplCard()
{
    QVBoxLayout* body = nullptr;
    QFrame* card = makeCard(this, &body);
    body->addLayout(makeCardHeader(card, QStringLiteral("DeepL（文字翻译）"),
                                   QStringLiteral("文字翻译 · 第 2 步"), QStringLiteral("badgeDe")));
    body->addWidget(makeDescLabel(
        QStringLiteral("用于托盘的“截图翻译（文字）”：把上一步识别出来的文字翻译成目标语言。DeepL API 免费版每月有 50 万字符免费额度；"
                       "API Key 以 :fx 结尾时自动使用免费版接口，否则使用付费 Pro 接口。"),
        card));
    body->addWidget(makeStepsLabel(
        QStringLiteral("获取步骤：\n"
                       "① 点击下方“DeepL API 产品页”注册 / 登录 DeepL 账号，并开通 API 免费版（DeepL API Free）；\n"
                       "② 打开“DeepL 账户页”，找到 DeepL API 的 Authentication Key（认证密钥）并复制；\n"
                       "③ 粘贴到下面的 API Key，点“测试连接”确认可用。"),
        card));
    body->addWidget(makeLinksLabel(card, {
        { QStringLiteral("https://www.deepl.com/zh/products/api"), QStringLiteral("DeepL API 产品页（开通免费版）") },
        { QStringLiteral("https://www.deepl.com/your-account"), QStringLiteral("登录后查看 API Key（账户页）") },
        { QStringLiteral("https://developers.deepl.com/docs"), QStringLiteral("DeepL API 文档") },
    }));

    auto* grid = makeFormGrid();
    m_deeplKey = new QLineEdit(card);
    m_deeplKey->setPlaceholderText(QStringLiteral("DeepL API Key（免费版以 :fx 结尾）"));
    addPasswordToggle(m_deeplKey);

    m_deeplSource = new QComboBox(card);
    m_deeplSource->addItem(QStringLiteral("自动检测"), QString());
    m_deeplSource->addItem(QStringLiteral("中文"), QStringLiteral("ZH"));
    m_deeplSource->addItem(QStringLiteral("英语"), QStringLiteral("EN"));
    m_deeplSource->addItem(QStringLiteral("日语"), QStringLiteral("JA"));
    m_deeplSource->addItem(QStringLiteral("韩语"), QStringLiteral("KO"));
    m_deeplSource->addItem(QStringLiteral("法语"), QStringLiteral("FR"));
    m_deeplSource->addItem(QStringLiteral("德语"), QStringLiteral("DE"));
    m_deeplSource->addItem(QStringLiteral("西班牙语"), QStringLiteral("ES"));
    m_deeplSource->addItem(QStringLiteral("俄语"), QStringLiteral("RU"));
    m_deeplSource->addItem(QStringLiteral("意大利语"), QStringLiteral("IT"));
    m_deeplSource->addItem(QStringLiteral("葡萄牙语"), QStringLiteral("PT"));
    m_deeplSource->addItem(QStringLiteral("荷兰语"), QStringLiteral("NL"));
    m_deeplSource->addItem(QStringLiteral("波兰语"), QStringLiteral("PL"));
    m_deeplSource->addItem(QStringLiteral("土耳其语"), QStringLiteral("TR"));
    m_deeplSource->addItem(QStringLiteral("乌克兰语"), QStringLiteral("UK"));
    m_deeplSource->addItem(QStringLiteral("瑞典语"), QStringLiteral("SV"));
    m_deeplSource->addItem(QStringLiteral("丹麦语"), QStringLiteral("DA"));
    m_deeplSource->addItem(QStringLiteral("芬兰语"), QStringLiteral("FI"));
    m_deeplSource->addItem(QStringLiteral("捷克语"), QStringLiteral("CS"));
    m_deeplSource->addItem(QStringLiteral("希腊语"), QStringLiteral("EL"));
    m_deeplSource->addItem(QStringLiteral("匈牙利语"), QStringLiteral("HU"));
    m_deeplSource->addItem(QStringLiteral("罗马尼亚语"), QStringLiteral("RO"));
    m_deeplSource->addItem(QStringLiteral("斯洛伐克语"), QStringLiteral("SK"));
    m_deeplSource->addItem(QStringLiteral("保加利亚语"), QStringLiteral("BG"));
    m_deeplSource->addItem(QStringLiteral("挪威语"), QStringLiteral("NB"));
    m_deeplSource->addItem(QStringLiteral("越南语"), QStringLiteral("VI"));
    m_deeplSource->addItem(QStringLiteral("泰语"), QStringLiteral("TH"));
    m_deeplSource->addItem(QStringLiteral("印尼语"), QStringLiteral("ID"));

    m_deeplTarget = new QComboBox(card);
    m_deeplTarget->addItem(QStringLiteral("中文（简体）"), QStringLiteral("ZH"));
    m_deeplTarget->addItem(QStringLiteral("中文（繁体）"), QStringLiteral("ZH-HANT"));
    m_deeplTarget->addItem(QStringLiteral("英语（美式）"), QStringLiteral("EN-US"));
    m_deeplTarget->addItem(QStringLiteral("英语（英式）"), QStringLiteral("EN-GB"));
    m_deeplTarget->addItem(QStringLiteral("日语"), QStringLiteral("JA"));
    m_deeplTarget->addItem(QStringLiteral("韩语"), QStringLiteral("KO"));
    m_deeplTarget->addItem(QStringLiteral("法语"), QStringLiteral("FR"));
    m_deeplTarget->addItem(QStringLiteral("德语"), QStringLiteral("DE"));
    m_deeplTarget->addItem(QStringLiteral("西班牙语"), QStringLiteral("ES"));
    m_deeplTarget->addItem(QStringLiteral("俄语"), QStringLiteral("RU"));
    m_deeplTarget->addItem(QStringLiteral("意大利语"), QStringLiteral("IT"));
    m_deeplTarget->addItem(QStringLiteral("葡萄牙语（巴西）"), QStringLiteral("PT-BR"));
    m_deeplTarget->addItem(QStringLiteral("葡萄牙语（葡萄牙）"), QStringLiteral("PT-PT"));
    m_deeplTarget->addItem(QStringLiteral("荷兰语"), QStringLiteral("NL"));
    m_deeplTarget->addItem(QStringLiteral("波兰语"), QStringLiteral("PL"));
    m_deeplTarget->addItem(QStringLiteral("土耳其语"), QStringLiteral("TR"));
    m_deeplTarget->addItem(QStringLiteral("乌克兰语"), QStringLiteral("UK"));
    m_deeplTarget->addItem(QStringLiteral("瑞典语"), QStringLiteral("SV"));
    m_deeplTarget->addItem(QStringLiteral("丹麦语"), QStringLiteral("DA"));
    m_deeplTarget->addItem(QStringLiteral("芬兰语"), QStringLiteral("FI"));
    m_deeplTarget->addItem(QStringLiteral("捷克语"), QStringLiteral("CS"));
    m_deeplTarget->addItem(QStringLiteral("希腊语"), QStringLiteral("EL"));
    m_deeplTarget->addItem(QStringLiteral("匈牙利语"), QStringLiteral("HU"));
    m_deeplTarget->addItem(QStringLiteral("罗马尼亚语"), QStringLiteral("RO"));
    m_deeplTarget->addItem(QStringLiteral("斯洛伐克语"), QStringLiteral("SK"));
    m_deeplTarget->addItem(QStringLiteral("保加利亚语"), QStringLiteral("BG"));
    m_deeplTarget->addItem(QStringLiteral("挪威语"), QStringLiteral("NB"));
    m_deeplTarget->addItem(QStringLiteral("越南语"), QStringLiteral("VI"));
    m_deeplTarget->addItem(QStringLiteral("泰语"), QStringLiteral("TH"));
    m_deeplTarget->addItem(QStringLiteral("印尼语"), QStringLiteral("ID"));

    int row = 0;
    grid->addWidget(makeFieldLabel(QStringLiteral("API Key"), card), row, 0);
    grid->addWidget(m_deeplKey, row++, 1);
    grid->addWidget(makeFieldLabel(QStringLiteral("源语言"), card), row, 0);
    grid->addWidget(m_deeplSource, row++, 1);
    grid->addWidget(makeFieldLabel(QStringLiteral("目标语言"), card), row, 0);
    grid->addWidget(m_deeplTarget, row++, 1);
    body->addLayout(grid);

    auto* testRow = new QHBoxLayout();
    testRow->setSpacing(10);
    m_deeplTestBtn = new QPushButton(QStringLiteral("测试连接"), card);
    m_deeplTestBtn->setObjectName(QStringLiteral("accentBtn"));
    m_deeplTestBtn->setCursor(Qt::PointingHandCursor);
    m_deeplStatus = new QLabel(card);
    m_deeplStatus->setObjectName(QStringLiteral("statusLabel"));
    m_deeplStatus->setWordWrap(true);
    m_deeplStatus->setVisible(false);
    testRow->addWidget(m_deeplTestBtn);
    testRow->addWidget(m_deeplStatus, 1);
    body->addLayout(testRow);

    connect(m_deeplTestBtn, &QPushButton::clicked, this, &SettingsDialog::testDeepl);
    return card;
}

// ============================ 全局快捷键 ============================
QWidget* SettingsDialog::buildHotkeyCard()
{
    QVBoxLayout* body = nullptr;
    QFrame* card = makeCard(this, &body);
    body->addLayout(makeCardHeader(card, QStringLiteral("全局快捷键"), QString(), QString()));
    body->addWidget(makeDescLabel(
        QStringLiteral("在任何程序里按下快捷键即可直接开始截图，不需要先去点托盘图标。点击输入框后直接按组合键（例如 Ctrl+Alt+A、Ctrl+Alt+S）。"
                       "至少需要一个 Ctrl / Alt / Shift / Win 修饰键（或单独使用 F1~F24）；留空表示不启用。"),
        card));

    auto* grid = makeFormGrid();

    m_hotkeyEdit = new QKeySequenceEdit(card);
    m_hotkeyEdit->setMaximumSequenceLength(1);
    m_hotkeyEdit->setMinimumWidth(220);
    auto* clear1 = new QPushButton(QStringLiteral("清除"), card);
    clear1->setObjectName(QStringLiteral("ghostBtn"));
    clear1->setCursor(Qt::PointingHandCursor);
    clear1->setToolTip(QStringLiteral("清除快捷键（不启用）"));
    auto* row1 = new QHBoxLayout();
    row1->setSpacing(8);
    row1->addWidget(m_hotkeyEdit, 1);
    row1->addWidget(clear1);

    m_hotkeyImageEdit = new QKeySequenceEdit(card);
    m_hotkeyImageEdit->setMaximumSequenceLength(1);
    m_hotkeyImageEdit->setMinimumWidth(220);
    auto* clear2 = new QPushButton(QStringLiteral("清除"), card);
    clear2->setObjectName(QStringLiteral("ghostBtn"));
    clear2->setCursor(Qt::PointingHandCursor);
    clear2->setToolTip(QStringLiteral("清除快捷键（不启用）"));
    auto* row2 = new QHBoxLayout();
    row2->setSpacing(8);
    row2->addWidget(m_hotkeyImageEdit, 1);
    row2->addWidget(clear2);

    grid->addWidget(makeFieldLabel(QStringLiteral("文字翻译"), card), 0, 0);
    grid->addLayout(row1, 0, 1);
    grid->addWidget(makeFieldLabel(QStringLiteral("图片翻译"), card), 1, 0);
    grid->addLayout(row2, 1, 1);
    body->addLayout(grid);

    connect(clear1, &QPushButton::clicked, this, [this]() { m_hotkeyEdit->clear(); });
    connect(clear2, &QPushButton::clicked, this, [this]() { m_hotkeyImageEdit->clear(); });
    return card;
}

void SettingsDialog::applyConfig(const AppConfig& cfg)
{
    m_baiduKey->setText(cfg.baiduApiKey);
    m_baiduSecret->setText(cfg.baiduSecretKey);
    selectComboData(m_baiduType, cfg.baiduOcrType);
    selectComboData(m_baiduLang, cfg.baiduLanguage);

    m_picAppId->setText(cfg.baiduPicAppId);
    m_picToken->setText(cfg.baiduPicToken);
    selectComboData(m_picSource, cfg.baiduPicSourceLang.isEmpty() ? QStringLiteral("auto") : cfg.baiduPicSourceLang);
    selectComboData(m_picTarget, cfg.baiduPicTargetLang.isEmpty() ? QStringLiteral("zh") : cfg.baiduPicTargetLang);
    const int viewIndex = m_picViewType->findData(cfg.baiduPicViewType == 0 ? 0 : 1);
    m_picViewType->setCurrentIndex(viewIndex >= 0 ? viewIndex : 0);

    m_deeplKey->setText(cfg.deeplApiKey);
    selectComboData(m_deeplSource, cfg.deeplSourceLang);
    selectComboData(m_deeplTarget, cfg.deeplTargetLang.isEmpty() ? QStringLiteral("ZH") : cfg.deeplTargetLang);

    m_hotkeyEdit->setKeySequence(QKeySequence::fromString(cfg.hotkey, QKeySequence::PortableText));
    m_hotkeyImageEdit->setKeySequence(QKeySequence::fromString(cfg.hotkeyImage, QKeySequence::PortableText));
}

AppConfig SettingsDialog::config() const
{
    AppConfig cfg;
    cfg.baiduApiKey = m_baiduKey->text().trimmed();
    cfg.baiduSecretKey = m_baiduSecret->text().trimmed();
    cfg.baiduOcrType = m_baiduType->currentData().toString();
    cfg.baiduLanguage = m_baiduLang->currentData().toString();

    cfg.baiduPicAppId = m_picAppId->text().trimmed();
    cfg.baiduPicToken = m_picToken->text().trimmed();
    cfg.baiduPicSourceLang = m_picSource->currentData().toString();
    cfg.baiduPicTargetLang = m_picTarget->currentData().toString();
    cfg.baiduPicViewType = m_picViewType->currentData().toInt();

    cfg.deeplApiKey = m_deeplKey->text().trimmed();
    cfg.deeplSourceLang = m_deeplSource->currentData().toString();
    cfg.deeplTargetLang = m_deeplTarget->currentData().toString();

    cfg.hotkey = portableKeyText(m_hotkeyEdit);
    cfg.hotkeyImage = portableKeyText(m_hotkeyImageEdit);
    return cfg;
}

void SettingsDialog::setTestStatus(QLabel* label, const QString& text, const QString& color)
{
    label->setText(text);
    label->setStyleSheet(QStringLiteral("color: %1;").arg(color));
    label->setVisible(!text.isEmpty());
}

void SettingsDialog::testBaidu()
{
    const AppConfig cfg = config();
    if (!cfg.hasBaiduConfig()) {
        setTestStatus(m_baiduStatus, QStringLiteral("请先填写 API Key 和 Secret Key"), QString::fromLatin1(kColorError));
        return;
    }
    m_baiduTestBtn->setEnabled(false);
    setTestStatus(m_baiduStatus, QStringLiteral("正在测试…"), QString::fromLatin1(kColorInfo));
    ApiClient::testBaidu(cfg, this, [this](bool ok, const QString& message) {
        m_baiduTestBtn->setEnabled(true);
        setTestStatus(m_baiduStatus, message, QString::fromLatin1(ok ? kColorOk : kColorError));
    });
}

void SettingsDialog::testDeepl()
{
    const AppConfig cfg = config();
    if (!cfg.hasDeeplConfig()) {
        setTestStatus(m_deeplStatus, QStringLiteral("请先填写 API Key"), QString::fromLatin1(kColorError));
        return;
    }
    m_deeplTestBtn->setEnabled(false);
    setTestStatus(m_deeplStatus, QStringLiteral("正在测试…"), QString::fromLatin1(kColorInfo));
    ApiClient::testDeepl(cfg, this, [this](bool ok, const QString& message) {
        m_deeplTestBtn->setEnabled(true);
        setTestStatus(m_deeplStatus, message, QString::fromLatin1(ok ? kColorOk : kColorError));
    });
}

void SettingsDialog::testBaiduPic()
{
    const AppConfig cfg = config();
    if (!cfg.hasBaiduPicConfig()) {
        setTestStatus(m_picStatus, QStringLiteral("请先填写 APPID 和 API Key"), QString::fromLatin1(kColorError));
        return;
    }
    m_picTestBtn->setEnabled(false);
    setTestStatus(m_picStatus, QStringLiteral("正在测试（会发起一次真实的图片翻译调用）…"), QString::fromLatin1(kColorInfo));
    ApiClient::testBaiduPicTrans(cfg, this, [this](bool ok, const QString& message) {
        m_picTestBtn->setEnabled(true);
        setTestStatus(m_picStatus, message, QString::fromLatin1(ok ? kColorOk : kColorError));
    });
}
