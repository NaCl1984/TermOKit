#pragma once

#include <vector>
#include "core/terminal.h"
#include "termokit_types.h"

namespace termokit {

class RenderHandler {
private:
    TerminalHandler& m_term;

public:
    explicit RenderHandler(TerminalHandler& term) noexcept : m_term(term) {}

    void printStr(const char* str);
    void printStr(const char* str, int cursorPosX, int cursorPosY);

    void printStr(const char32_t* str);
    void printStr(const char32_t* str, int cursorPosX, int cursorPosY);

    void printStr16Colors(const std::vector<ConBackChar>& str);
    void printStr16Colors(const std::vector<ConBackChar>& str, int cursorPosX, int cursorPosY);
};

} // namespace termokit