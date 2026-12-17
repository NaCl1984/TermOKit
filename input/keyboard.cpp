#include "input/keyboard.h"

namespace termokit {

bool KeyboardHandler::isKeyPressed(KeyboardKey key) const noexcept {
#ifdef _WIN32
    if (!m_term.IsConsoleInFocus()) {
        return false;
    }
#endif
    return currentState.get(static_cast<size_t>(key));
}

bool KeyboardHandler::isKeyReleased(KeyboardKey key) const noexcept {
#ifdef _WIN32
    if (!m_term.IsConsoleInFocus()) {
        return false;
    }
#endif
    return !currentState.get(static_cast<size_t>(key));
}

bool KeyboardHandler::isKeyJustPressed(KeyboardKey key) const noexcept {
#ifdef _WIN32
    if (!m_term.IsConsoleInFocus()) {
        return false;
    }
#endif
    return justPressedLock.get(static_cast<size_t>(key));
}

bool KeyboardHandler::isKeyJustReleased(KeyboardKey key) const noexcept {
#ifdef _WIN32
    if (!m_term.IsConsoleInFocus()) {
        return false;
    }
#endif
    return justReleaseLock.get(static_cast<size_t>(key));
}

void KeyboardHandler::updateKey(KeyEvent event) noexcept {
    const size_t key = static_cast<size_t>(event.getKeyCode());
    const bool state = event.getState();
    const bool oldState = currentState.get(key);

    if (!oldState && state) {
        justPressedLock.set(key, true);
    }
    if (oldState && !state) {
        justReleaseLock.set(key, true);
    }

    currentState.set(key, state);
}

void KeyboardHandler::updateInput() noexcept {
    justPressedLock.clear();
    justReleaseLock.clear();
}

} // namespace termokit