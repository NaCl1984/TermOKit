#pragma once

#include "core/terminal.h"
#include "termokit_types.h"

namespace termokit {

class MouseHandler {
private:
    TerminalHandler& m_term;
    KeysStates currentState;
    KeysStates justPressedLock;
    KeysStates justReleaseLock;

public:
    explicit MouseHandler(TerminalHandler& term) noexcept : m_term(term) {}

    bool isKeyPressed(MouseKey key) const noexcept;
    bool isKeyReleased(MouseKey key) const noexcept;
    bool isKeyJustPressed(MouseKey key) const noexcept;
    bool isKeyJustReleased(MouseKey key) const noexcept;

    void updateKey(MouseEvent event) noexcept;
    void updateInput() noexcept;
};

} // namespace termokit