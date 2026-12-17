#pragma once

#include <QAbstractNativeEventFilter>
#include <QKeySequence>
#include <QObject>

// Windows 全局快捷键（RegisterHotKey），空快捷键表示不启用。
// 每个实例使用独立的快捷键 ID，可同时注册多个全局快捷键。
class GlobalHotkey : public QObject, public QAbstractNativeEventFilter
{
    Q_OBJECT
public:
    explicit GlobalHotkey(int hotkeyId, QObject* parent = nullptr);
    ~GlobalHotkey() override;

    // 注册快捷键；sequence 为空时仅注销当前快捷键并返回 true
    bool registerShortcut(const QKeySequence& sequence, QString* error = nullptr);
    void unregisterShortcut();
    bool isRegistered() const { return m_registered; }
    QKeySequence shortcut() const { return m_sequence; }

signals:
    void activated();

protected:
    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

private:
    int m_baseId = -1;
    int m_id = -1;
    bool m_registered = false;
    QKeySequence m_sequence;
};
