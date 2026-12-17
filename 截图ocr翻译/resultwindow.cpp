#include "stdafx.h"
#include "resultwindow.h"

namespace {
const char* kColorInfo = "#0969da";
const char* kColorOk = "#1a7f37";
const char* kColorError = "#cf222e";
}

ResultWindow::ResultWindow(QWidget* parent)
    : QWidget(parent, Qt::Tool | Qt::WindowStaysOnTopHint | Qt::WindowTitleHint | Qt::WindowCloseButtonHint)
{
    setWindowTitle(QStringLiteral("截图翻译结果"));
    setAttribute(Qt::WA_DeleteOnClose, true);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 12, 14, 12);
    layout->setSpacing(8);

    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    m_status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(m_status);

    m_translation = new QPlainTextEdit(this);
    m_translation->setReadOnly(true);
    m_translation->setPlaceholderText(QStringLiteral("译文将显示在这里"));
    QFont tf = m_translation->font();
    tf.setPointSizeF(tf.pointSizeF() + 2.0);
    m_translation->setFont(tf);
    layout->addWidget(m_translation, 3);

    m_sourceTitle = new QLabel(QStringLiteral("原文（OCR 识别结果）"), this);
    m_sourceTitle->setStyleSheet(QStringLiteral("color: gray;"));
    layout->addWidget(m_sourceTitle);

    m_source = new QPlainTextEdit(this);
    m_source->setReadOnly(true);
    m_source->setPlaceholderText(QStringLiteral("识别出的原文将显示在这里"));
    layout->addWidget(m_source, 2);

    auto* buttonRow = new QHBoxLayout();
    buttonRow->setSpacing(8);
    m_copyTranslationBtn = new QPushButton(QStringLiteral("复制译文"), this);
    m_copySourceBtn = new QPushButton(QStringLiteral("复制原文"), this);
    auto* closeBtn = new QPushButton(QStringLiteral("关闭"), this);
    buttonRow->addWidget(m_copyTranslationBtn);
    buttonRow->addWidget(m_copySourceBtn);
    buttonRow->addStretch(1);
    buttonRow->addWidget(closeBtn);
    layout->addLayout(buttonRow);

    connect(m_copyTranslationBtn, &QPushButton::clicked, this, [this]() {
        copyText(m_translation->toPlainText(), QStringLiteral("译文"));
    });
    connect(m_copySourceBtn, &QPushButton::clicked, this, [this]() {
        copyText(m_source->toPlainText(), QStringLiteral("原文"));
    });
    connect(closeBtn, &QPushButton::clicked, this, &QWidget::close);

    resize(560, 420);
}

void ResultWindow::setStatus(const QString& text, const QString& color)
{
    m_status->setText(text);
    m_status->setStyleSheet(QStringLiteral("color: %1;").arg(color));
    m_status->setVisible(!text.isEmpty());
}

void ResultWindow::copyText(const QString& text, const QString& what)
{
    if (text.isEmpty())
        return;
    QGuiApplication::clipboard()->setText(text);
    setStatus(QStringLiteral("已复制%1到剪贴板").arg(what), QString::fromLatin1(kColorOk));
}

void ResultWindow::positionNear(const QRect& anchor, QScreen* screen)
{
    if (!screen)
        screen = QGuiApplication::screenAt(anchor.center());
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    if (!screen)
        return;

    const QRect avail = screen->availableGeometry();
    const QSize sz = size();

    int x = anchor.right() + 12;
    int y = anchor.top();
    if (x + sz.width() > avail.right() + 1)
        x = anchor.left() - 12 - sz.width();
    if (x < avail.left())
        x = anchor.center().x() - sz.width() / 2;
    if (y + sz.height() > avail.bottom() + 1)
        y = avail.bottom() - sz.height() + 1;
    if (y < avail.top())
        y = avail.top();
    if (x < avail.left())
        x = avail.left();
    if (x + sz.width() > avail.right() + 1)
        x = qMax(avail.left(), avail.right() - sz.width() + 1);
    move(x, y);
}

void ResultWindow::showLoading(const QRect& globalLogicalRect, QScreen* screen, const QString& message)
{
    m_anchorRect = globalLogicalRect;
    m_anchorScreen = screen;

    m_source->clear();
    m_translation->clear();
    m_copyTranslationBtn->setEnabled(false);
    m_copySourceBtn->setEnabled(false);
    setStatus(message, QString::fromLatin1(kColorInfo));

    resize(560, 420);
    show();
    positionNear(m_anchorRect, m_anchorScreen);
    raise();
    activateWindow();
}

void ResultWindow::setStage(const QString& message)
{
    setStatus(message, QString::fromLatin1(kColorInfo));
}

void ResultWindow::showResult(const QString& sourceText, const QString& translatedText)
{
    m_source->setPlainText(sourceText);
    m_translation->setPlainText(translatedText);
    m_copyTranslationBtn->setEnabled(!translatedText.isEmpty());
    m_copySourceBtn->setEnabled(!sourceText.isEmpty());
    setStatus(QStringLiteral("翻译完成"), QString::fromLatin1(kColorOk));
    if (!isVisible()) {
        show();
        positionNear(m_anchorRect, m_anchorScreen);
    }
    raise();
}

void ResultWindow::showError(const QString& error)
{
    m_copyTranslationBtn->setEnabled(false);
    m_copySourceBtn->setEnabled(false);
    setStatus(error, QString::fromLatin1(kColorError));
    if (!isVisible()) {
        show();
        positionNear(m_anchorRect, m_anchorScreen);
    }
    raise();
}

void ResultWindow::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape) {
        close();
        return;
    }
    QWidget::keyPressEvent(event);
}
