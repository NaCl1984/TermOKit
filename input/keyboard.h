#pragma once

#include "core/terminal.h"
#include "termokit_types.h"

namespace termokit {

class KeyboardHandler {
private:
    TerminalHandler& m_term;
    KeysStates currentState;
    KeysStates justPressedLock;
    KeysStates justReleaseLock;

public:
    explicit KeyboardHandler(TerminalHandler& term) noexcept : m_term(term) {}

    bool isKeyPressed(KeyboardKey key) const noexcept;
    bool isKeyReleased(KeyboardKey key) const noexcept;
    bool isKeyJustPressed(KeyboardKey key) const noexcept;
    bool isKeyJustReleased(KeyboardKey key) const noexcept;

    void updateKey(KeyEvent event) noexcept;
    void updateInput() noexcept;
};

} // namespace termokit