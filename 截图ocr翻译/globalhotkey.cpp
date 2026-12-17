#include "stdafx.h"
#include "globalhotkey.h"

#include <windows.h>

namespace {

UINT nativeKeyFromQtKey(int key)
{
    if (key >= Qt::Key_A && key <= Qt::Key_Z)
        return static_cast<UINT>('A' + (key - Qt::Key_A));
    if (key >= Qt::Key_0 && key <= Qt::Key_9)
        return static_cast<UINT>('0' + (key - Qt::Key_0));
    if (key >= Qt::Key_F1 && key <= Qt::Key_F24)
        return static_cast<UINT>(VK_F1 + (key - Qt::Key_F1));

    switch (key) {
    case Qt::Key_Space:        return VK_SPACE;
    case Qt::Key_Tab:          return VK_TAB;
    case Qt::Key_Backspace:    return VK_BACK;
    case Qt::Key_Insert:       return VK_INSERT;
    case Qt::Key_Delete:       return VK_DELETE;
    case Qt::Key_Home:         return VK_HOME;
    case Qt::Key_End:          return VK_END;
    case Qt::Key_PageUp:       return VK_PRIOR;
    case Qt::Key_PageDown:     return VK_NEXT;
    case Qt::Key_Left:         return VK_LEFT;
    case Qt::Key_Right:        return VK_RIGHT;
    case Qt::Key_Up:           return VK_UP;
    case Qt::Key_Down:         return VK_DOWN;
    case Qt::Key_Print:        return VK_SNAPSHOT;
    case Qt::Key_Pause:        return VK_PAUSE;
    case Qt::Key_Comma:        return VK_OEM_COMMA;
    case Qt::Key_Period:       return VK_OEM_PERIOD;
    case Qt::Key_Slash:        return VK_OEM_2;
    case Qt::Key_Backslash:    return VK_OEM_5;
    case Qt::Key_Minus:        return VK_OEM_MINUS;
    case Qt::Key_Equal:        return VK_OEM_PLUS;
    case Qt::Key_BracketLeft:  return VK_OEM_4;
    case Qt::Key_BracketRight: return VK_OEM_6;
    case Qt::Key_Semicolon:    return VK_OEM_1;
    case Qt::Key_Apostrophe:   return VK_OEM_7;
    case Qt::Key_QuoteLeft:    return VK_OEM_3;
    default:                   return 0;
    }
}

} // namespace

GlobalHotkey::GlobalHotkey(int hotkeyId, QObject* parent)
    : QObject(parent)
    , m_baseId(hotkeyId)
{
    if (qApp)
        qApp->installNativeEventFilter(this);
}

GlobalHotkey::~GlobalHotkey()
{
    unregisterShortcut();
    if (qApp)
        qApp->removeNativeEventFilter(this);
}

bool GlobalHotkey::registerShortcut(const QKeySequence& sequence, QString* error)
{
    unregisterShortcut();
    if (sequence.isEmpty())
        return true;

    const QKeyCombination combo = sequence[0];
    const Qt::KeyboardModifiers qmods = combo.keyboardModifiers();
    const int key = combo.key();

    UINT mods = MOD_NOREPEAT;
    if (qmods.testFlag(Qt::ControlModifier)) mods |= MOD_CONTROL;
    if (qmods.testFlag(Qt::AltModifier))     mods |= MOD_ALT;
    if (qmods.testFlag(Qt::ShiftModifier))   mods |= MOD_SHIFT;
    if (qmods.testFlag(Qt::MetaModifier))    mods |= MOD_WIN;

    const UINT vk = nativeKeyFromQtKey(key);
    if (vk == 0) {
        if (error) *error = QStringLiteral("不支持的按键，请换一个组合键");
        return false;
    }
    const bool hasModifier = (mods & ~static_cast<UINT>(MOD_NOREPEAT)) != 0;
    const bool isFunctionKey = (key >= Qt::Key_F1 && key <= Qt::Key_F24);
    if (!hasModifier && !isFunctionKey) {
        if (error) *error = QStringLiteral("至少需要一个修饰键（Ctrl / Alt / Shift / Win），或单独使用 F1~F24");
        return false;
    }

    if (!RegisterHotKey(nullptr, m_baseId, mods, vk)) {
        if (error) *error = QStringLiteral("该快捷键已被其他程序占用");
        return false;
    }
    m_id = m_baseId;
    m_registered = true;
    m_sequence = QKeySequence(sequence[0]);
    return true;
}

void GlobalHotkey::unregisterShortcut()
{
    if (m_registered && m_id >= 0)
        UnregisterHotKey(nullptr, m_id);
    m_registered = false;
    m_id = -1;
    m_sequence = QKeySequence();
}

bool GlobalHotkey::nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result)
{
    Q_UNUSED(result);
    if (!m_registered)
        return false;
    if (eventType != "windows_generic_MSG" && eventType != "windows_dispatcher_MSG")
        return false;

    MSG* msg = static_cast<MSG*>(message);
    if (msg && msg->message == WM_HOTKEY && static_cast<int>(msg->wParam) == m_id) {
        // 排队触发，避免在原生消息分发过程中直接开启截图遮罩
        QMetaObject::invokeMethod(this, [this]() { emit activated(); }, Qt::QueuedConnection);
    }
    return false;
}
