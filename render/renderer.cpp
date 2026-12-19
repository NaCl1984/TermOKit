#include "renderer.h"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <string>
#include <cstdint>

#ifdef _WIN32
    #include <windows.h>
#elif defined(__linux__)
    #include <unistd.h>
#endif

namespace termokit {

namespace {

std::string wcharToUtf8(wchar_t ch) {
    const uint32_t cp = static_cast<uint32_t>(ch);
    std::string out;

    if (cp < 0x80U) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800U) {
        out.push_back(static_cast<char>(0xC0U | (cp >> 6)));
        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
    } else if (cp <= 0xFFFFU) {
        out.push_back(static_cast<char>(0xE0U | (cp >> 12)));
        out.push_back(static_cast<char>(0x80U | ((cp >> 6) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
    } else {
        out.push_back(static_cast<char>(0xF0U | (cp >> 18)));
        out.push_back(static_cast<char>(0x80U | ((cp >> 12) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | ((cp >> 6) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
    }

    return out;
}

std::string codepointToUtf8(char32_t ch) {
    uint32_t cp = static_cast<uint32_t>(ch);
    if (cp > 0x10FFFFU || (cp >= 0xD800U && cp <= 0xDFFFU)) {
        cp = 0xFFFD;
    }

    std::string out;
    if (cp < 0x80U) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800U) {
        out.push_back(static_cast<char>(0xC0U | (cp >> 6)));
        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
    } else if (cp <= 0xFFFFU) {
        out.push_back(static_cast<char>(0xE0U | (cp >> 12)));
        out.push_back(static_cast<char>(0x80U | ((cp >> 6) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
    } else {
        out.push_back(static_cast<char>(0xF0U | (cp >> 18)));
        out.push_back(static_cast<char>(0x80U | ((cp >> 12) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | ((cp >> 6) & 0x3FU)));
        out.push_back(static_cast<char>(0x80U | (cp & 0x3FU)));
    }

    return out;
}

std::string makeTrueColorFg(ColorRGB c) {
    return "\x1b[38;2;" + std::to_string(c.r) + ";" + std::to_string(c.g) + ";" + std::to_string(c.b) + "m";
}

std::string makeTrueColorBg(ColorRGB c) {
    return "\x1b[48;2;" + std::to_string(c.r) + ";" + std::to_string(c.g) + ";" + std::to_string(c.b) + "m";
}

} // namespace

void RenderHandler::printStr(const char32_t* str){
    if (!str) return;

#ifdef _WIN32

    std::wstring wideStr;
    for (const char32_t* p = str; *p != U'\0'; ++p) {
        uint32_t cp = static_cast<uint32_t>(*p);
        if (cp > 0x10FFFFU || (cp >= 0xD800U && cp <= 0xDFFFU)) {
            wideStr.push_back(L'\uFFFD');
        } else if (cp <= 0xFFFFU) {
            wideStr.push_back(static_cast<wchar_t>(cp));
        } else {
            cp -= 0x10000U;
            wideStr.push_back(static_cast<wchar_t>(0xD800U + (cp >> 10)));
            wideStr.push_back(static_cast<wchar_t>(0xDC00U + (cp & 0x3FFU)));
        }
    }
    if (wideStr.empty()) return;
    
    WriteConsoleW(m_term.hConsoleOut, wideStr.c_str(), static_cast<DWORD>(wideStr.size()), nullptr, nullptr);
#elif defined(__linux__)
std::string out;
    for (const char32_t* p = str; *p != U'\0'; ++p) {
        out += codepointToUtf8(*p);
    }
    if (out.empty()) return;

    const char syncStart[] = "\x1b[?2026h";
    const char syncEnd[] = "\x1b[?2026l";
    (void)write(STDOUT_FILENO, syncStart, sizeof(syncStart) - 1);

    const char* p = out.data();
    size_t len = out.size();
    while (len > 0) {
        const ssize_t w = write(STDOUT_FILENO, p, len);
        if (w < 0) {
            if (errno == EINTR) continue;
            break;
        }
        p += static_cast<size_t>(w);
        len -= static_cast<size_t>(w);
    }

    (void)write(STDOUT_FILENO, syncEnd, sizeof(syncEnd) - 1);
#endif
}

void RenderHandler::printStr(const char32_t* str, int cursorPosX, int cursorPosY){
    m_term.setCursorPos(cursorPosX, cursorPosY);
    printStr(str);
}

void RenderHandler::printStr(const char* str) {
    if (!str) return;

#ifdef _WIN32
    const int wlen = MultiByteToWideChar(CP_UTF8, 0, str, -1, nullptr, 0);
    if (wlen <= 1) return;

    std::wstring wideStr(static_cast<size_t>(wlen), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, str, -1, &wideStr[0], wlen);
    WriteConsoleW(m_term.hConsoleOut, wideStr.c_str(), static_cast<DWORD>(wlen - 1), nullptr, nullptr);
#elif defined(__linux__)
    const char syncStart[] = "\x1b[?2026h";
    const char syncEnd[] = "\x1b[?2026l";
    (void)write(STDOUT_FILENO, syncStart, sizeof(syncStart) - 1);

    const char* p = str;
    size_t len = std::strlen(str);
    while (len > 0) {
        const ssize_t w = write(STDOUT_FILENO, p, len);
        if (w < 0) {
            if (errno == EINTR) continue;
            break;
        }
        p += static_cast<size_t>(w);
        len -= static_cast<size_t>(w);
    }

    (void)write(STDOUT_FILENO, syncEnd, sizeof(syncEnd) - 1);
#endif
}

void RenderHandler::printStr(const char* str, int cursorPosX, int cursorPosY) {
    m_term.setCursorPos(cursorPosX, cursorPosY);
    printStr(str);
}

void RenderHandler::printStr16Colors(const std::vector<ConBackChar>& str) {
    if (str.empty()) return;

#ifdef _WIN32
    int termW = 0;
    int termH = 0;
    m_term.getTerminalSize(termW, termH);
    if (termW <= 0 || termH <= 0) return;

    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    if (!GetConsoleScreenBufferInfo(m_term.hConsoleOut, &csbi)) return;

    const int cols = (std::min)(static_cast<int>(str.size()), termW);
    const int rows = (static_cast<int>(str.size()) + termW - 1) / termW;
    const COORD bufferSize = {static_cast<SHORT>(cols), static_cast<SHORT>(rows)};
    const COORD bufferCoord = {0, 0};

    SMALL_RECT writeRegion{};
    writeRegion.Left = csbi.dwCursorPosition.X;
    writeRegion.Top = csbi.dwCursorPosition.Y;
    writeRegion.Right = static_cast<SHORT>(csbi.dwCursorPosition.X + bufferSize.X - 1);
    writeRegion.Bottom = static_cast<SHORT>(csbi.dwCursorPosition.Y + bufferSize.Y - 1);

    const size_t totalCells = static_cast<size_t>(bufferSize.X) * static_cast<size_t>(bufferSize.Y);
    std::vector<CHAR_INFO> buffer(totalCells);

    for (size_t i = 0; i < totalCells; ++i) {
        if (i < str.size()) {
            buffer[i].Char.UnicodeChar = str[i].ch;
            const WORD fg = static_cast<WORD>(static_cast<uint8_t>(str[i].fgIdx) & 0x0FU);
            const WORD bg = static_cast<WORD>(static_cast<uint8_t>(str[i].bgIdx) & 0x0FU);
            buffer[i].Attributes = static_cast<WORD>((bg << 4) | fg);
        } else {
            buffer[i].Char.UnicodeChar = L' ';
            buffer[i].Attributes = static_cast<WORD>((m_term.m_bgIdx << 4) | m_term.m_fgIdx);
        }
    }

    WriteConsoleOutputW(m_term.hConsoleOut, buffer.data(), bufferSize, bufferCoord, &writeRegion);

    const SHORT nextX = static_cast<SHORT>((csbi.dwCursorPosition.X + static_cast<int>(str.size())) % (std::max)(1, termW));
    const SHORT nextY = static_cast<SHORT>(csbi.dwCursorPosition.Y + (static_cast<int>(str.size()) / (std::max)(1, termW)));
    const COORD newCursorPos = {nextX, nextY};
    SetConsoleCursorPosition(m_term.hConsoleOut, newCursorPos);
#elif defined(__linux__)
    const ColorRGB& fg = m_term.m_palette[static_cast<uint8_t>(m_term.m_fgIdx)];
    const ColorRGB& bg = m_term.m_palette[static_cast<uint8_t>(m_term.m_bgIdx)];
    const std::string restoreColors = makeTrueColorFg(fg) + makeTrueColorBg(bg);

    std::string outStr;
    outStr.reserve(str.size() * 24);

    for (size_t i = 0; i < str.size(); ++i) {
        const ColorRGB& curFg = m_term.m_palette[static_cast<uint8_t>(str[i].fgIdx)];
        const ColorRGB& curBg = m_term.m_palette[static_cast<uint8_t>(str[i].bgIdx)];

        outStr += makeTrueColorFg(curFg) + makeTrueColorBg(curBg);
        outStr += wcharToUtf8(str[i].ch);
    }

    outStr += restoreColors;
    printStr(outStr.c_str());
#endif
}

void RenderHandler::printStr16Colors(const std::vector<ConBackChar>& str, int cursorPosX, int cursorPosY) {
    m_term.setCursorPos(cursorPosX, cursorPosY);
    printStr16Colors(str);
}

} // namespace termokit