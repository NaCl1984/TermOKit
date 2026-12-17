#pragma once

#include "core/terminal.h"
#include "termokit_types.h"

namespace termokit {

class GamepadHandler {
private:
    TerminalHandler& m_term;
    KeysStates currentState;
    KeysStates justPressedLock;
    KeysStates justReleaseLock;

public:
    explicit GamepadHandler(TerminalHandler& term) noexcept : m_term(term) {}

    bool isKeyPressed(GamepadKey key) const noexcept;
    bool isKeyReleased(GamepadKey key) const noexcept;
    bool isKeyJustPressed(GamepadKey key) const noexcept;
    bool isKeyJustReleased(GamepadKey key) const noexcept;

    void updateKey(KeyEvent event) noexcept;
    void updateInput() noexcept;
};

} // namespace termokit