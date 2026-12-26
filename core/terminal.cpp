#include "terminal.h"

#include <algorithm>
#include <cstring>
#include <iomanip>
#include <sstream>

#ifdef _WIN32
    #pragma comment(lib, "user32.lib")
#elif defined(__linux__)
    #include <poll.h>
    #include <fcntl.h>
#endif

namespace termokit {

#ifdef _WIN32

bool TerminalHandler::IsConsoleInFocus() {
    HWND consoleHwnd = GetConsoleWindow();
    if (!consoleHwnd) return false;

    HWND foregroundHwnd = GetForegroundWindow();
    if (!foregroundHwnd) return false;

    if (foregroundHwnd == consoleHwnd) return true;

    HWND parentHwnd = consoleHwnd;
    while (parentHwnd != nullptr) {
        if (parentHwnd == foregroundHwnd) return true;
        parentHwnd = GetParent(parentHwnd);
    }

    DWORD consoleProcId = 0;
    DWORD foregroundProcId = 0;
    GetWindowThreadProcessId(consoleHwnd, &consoleProcId);
    GetWindowThreadProcessId(foregroundHwnd, &foregroundProcId);

    return (consoleProcId != 0 && consoleProcId == foregroundProcId);
}

bool TerminalHandler::isWindowsTerminal() {
    wchar_t buf[64]{};
    const DWORD cap = static_cast<DWORD>(sizeof(buf) / sizeof(buf[0]));
    const DWORD len = GetEnvironmentVariableW(L"WT_SESSION", buf, cap);
    return (len > 0 && len < cap);
}

bool TerminalHandler::setBufferInfo(CONSOLE_SCREEN_BUFFER_INFOEX& info) {
    if (hConsoleOut == nullptr || hConsoleOut == INVALID_HANDLE_VALUE || isWindowsTerminal()) {
        return false;
    }
    info.cbSize = sizeof(CONSOLE_SCREEN_BUFFER_INFOEX);
    if (m_baseWinHeight > 0) {
        info.srWindow.Bottom = static_cast<SHORT>(info.srWindow.Top + m_baseWinHeight);
    }
    return SetConsoleScreenBufferInfoEx(hConsoleOut, &info) != FALSE;
}

#endif

void TerminalHandler::init(const Config& config) {
    m_palette = config.palette;

    init();

    setCursorVisibility(config.cursorVisibility);
}

void TerminalHandler::init() {
    if(m_hasInit.exchange(true, std::memory_order_acq_rel)) return;

    #ifdef _WIN32
    hConsoleOut = GetStdHandle(STD_OUTPUT_HANDLE);
    hConsoleIn = GetStdHandle(STD_INPUT_HANDLE);
    if (hConsoleOut == INVALID_HANDLE_VALUE || hConsoleIn == INVALID_HANDLE_VALUE) {
        return;
    }

    originalConsoleInfo.cbSize = sizeof(CONSOLE_SCREEN_BUFFER_INFOEX);
    if (GetConsoleScreenBufferInfoEx(hConsoleOut, &originalConsoleInfo)) {
        m_originalTextAttr = originalConsoleInfo.wAttributes;
        m_baseWinHeight = originalConsoleInfo.srWindow.Bottom - originalConsoleInfo.srWindow.Top + 1;
    }

    DWORD outMode = 0;
    if (GetConsoleMode(hConsoleOut, &outMode)) {
        originalOutMode = outMode;
        outMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        SetConsoleMode(hConsoleOut, outMode);
    }

    DWORD inMode = 0;
    if (GetConsoleMode(hConsoleIn, &inMode)) {
        originalInMode = inMode;
        inMode |= ENABLE_MOUSE_INPUT | ENABLE_EXTENDED_FLAGS;
        inMode &= ~ENABLE_QUICK_EDIT_MODE;
        SetConsoleMode(hConsoleIn, inMode);
    }

    setPalette(m_palette);
#elif defined(__linux__)
    tcgetattr(STDIN_FILENO, &orig_termios);

    struct termios raw = orig_termios;
    cfmakeraw(&raw);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    raw.c_oflag |= (OPOST | ONLCR);
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);

    const char enableSeq[] = "\x1b[?1000h\x1b[?1002h\x1b[?1006h\x1b[?1003h\x1b[?1004h\x1b[>11u\x1b[?u";
    (void)write(STDOUT_FILENO, enableSeq, sizeof(enableSeq) - 1);
#endif
}

void TerminalHandler::shutdown() {
    if(!m_hasInit.exchange(false, std::memory_order_acq_rel)) return;

    #ifdef _WIN32
    const char showCursor[] = "\x1b[?25h";
    WriteConsoleA(hConsoleOut, showCursor, static_cast<DWORD>(sizeof(showCursor) - 1), nullptr, nullptr);
    setBufferInfo(originalConsoleInfo);
    if (m_originalTextAttr != 0) {
        SetConsoleTextAttribute(hConsoleOut, m_originalTextAttr);
    }

    if (originalOutMode != 0) SetConsoleMode(hConsoleOut, originalOutMode);
    if (originalInMode != 0) SetConsoleMode(hConsoleIn, originalInMode);

    if (isWindowsTerminal()) {
        const char resetPal[] = "\x1b]104\x07";
        WriteConsoleA(hConsoleOut, resetPal, static_cast<DWORD>(sizeof(resetPal) - 1), nullptr, nullptr);
    }

    if (hConsoleIn != nullptr && hConsoleIn != INVALID_HANDLE_VALUE) {
        FlushConsoleInputBuffer(hConsoleIn);
    }
#elif defined(__linux__)
    const char disableSeq[] = "\x1b[?1006l\x1b[?1002l\x1b[?1000l\x1b[?1003l\x1b[?1004l\x1b[?25h\x1b[<u";
    (void)write(STDOUT_FILENO, disableSeq, sizeof(disableSeq) - 1);

    tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
#endif
}

void TerminalHandler::clearScreen() {
#ifdef _WIN32
    if (hConsoleOut == INVALID_HANDLE_VALUE) return;

    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    if (!GetConsoleScreenBufferInfo(hConsoleOut, &csbi)) return;

    const DWORD cellCount = static_cast<DWORD>(csbi.dwSize.X) * static_cast<DWORD>(csbi.dwSize.Y);
    DWORD count = 0;
    const COORD homeCoords = {0, 0};

    FillConsoleOutputCharacterA(hConsoleOut, ' ', cellCount, homeCoords, &count);
    FillConsoleOutputAttribute(hConsoleOut, csbi.wAttributes, cellCount, homeCoords, &count);
    SetConsoleCursorPosition(hConsoleOut, homeCoords);
#elif defined(__linux__)
    const char seq[] = "\033[0m\033[2J\033[3J\033[H";
    (void)write(STDOUT_FILENO, seq, sizeof(seq) - 1);
#endif
}

void TerminalHandler::setPalette(const std::array<ColorRGB, 16>& palette) {
    m_palette = palette;

#ifdef _WIN32
    if (isWindowsTerminal()) {
        std::wostringstream woss;
        for (int i = 0; i < 16; ++i) {
            woss << L"\x1b]4;" << std::dec << i << L";#"
                 << std::hex << std::setfill(L'0') << std::setw(2) << static_cast<int>(m_palette[i].b)
                 << std::hex << std::setfill(L'0') << std::setw(2) << static_cast<int>(m_palette[i].g)
                 << std::hex << std::setfill(L'0') << std::setw(2) << static_cast<int>(m_palette[i].r)
                 << L"\x07";
        }
        const std::wstring wseq = woss.str();
        DWORD written = 0;
        WriteConsoleW(hConsoleOut, wseq.data(), static_cast<DWORD>(wseq.size()), &written, nullptr);
    } else if (hConsoleOut != nullptr && hConsoleOut != INVALID_HANDLE_VALUE) {
        CONSOLE_SCREEN_BUFFER_INFOEX info{};
        info.cbSize = sizeof(CONSOLE_SCREEN_BUFFER_INFOEX);
        if (GetConsoleScreenBufferInfoEx(hConsoleOut, &info)) {
            for (int i = 0; i < 16; ++i) {
                info.ColorTable[i] = RGB(m_palette[i].r, m_palette[i].g, m_palette[i].b);
            }
            setBufferInfo(info);
        }
    }
#endif
}

void TerminalHandler::setFgColorIndex(uint4_t fgIdx) {
    m_fgIdx = fgIdx;

#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFOEX info{};
    info.cbSize = sizeof(CONSOLE_SCREEN_BUFFER_INFOEX);
    if (!GetConsoleScreenBufferInfoEx(hConsoleOut, &info)) {
        return;
    }

    info.wAttributes = static_cast<WORD>((static_cast<uint8_t>(m_bgIdx) << 4) | static_cast<uint8_t>(m_fgIdx));
    setBufferInfo(info);
#endif
}

void TerminalHandler::setBgColorIndex(uint4_t bgIdx) {
    m_bgIdx = bgIdx;

#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFOEX info{};
    info.cbSize = sizeof(CONSOLE_SCREEN_BUFFER_INFOEX);
    if (!GetConsoleScreenBufferInfoEx(hConsoleOut, &info)) {
        return;
    }

    info.wAttributes = static_cast<WORD>((static_cast<uint8_t>(m_bgIdx) << 4) | static_cast<uint8_t>(m_fgIdx));
    setBufferInfo(info);
#endif
}

void TerminalHandler::setCursorPos(int x, int y) {
#ifdef _WIN32
    const COORD position = {static_cast<SHORT>(x), static_cast<SHORT>(y)};
    SetConsoleCursorPosition(hConsoleOut, position);
#elif defined(__linux__)
    const std::string pos = "\033[" + std::to_string(y + 1) + ";" + std::to_string(x + 1) + "H";
    (void)write(STDOUT_FILENO, pos.c_str(), pos.size());
#endif
}

void TerminalHandler::setCursorVisibility(bool visibility) {
    const char* seq = visibility ? "\x1b[?25h" : "\x1b[?25l";

#ifdef _WIN32
    WriteConsoleA(hConsoleOut, seq, static_cast<DWORD>(std::strlen(seq)), nullptr, nullptr);
#elif defined(__linux__)
    (void)write(STDOUT_FILENO, seq, std::strlen(seq));
#endif
}

void TerminalHandler::getTerminalSize(int& width, int& height) {
#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    if (GetConsoleScreenBufferInfo(hConsoleOut, &csbi)) {
        width = csbi.srWindow.Right - csbi.srWindow.Left + 1;
        height = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
        return;
    }
#elif defined(__linux__)
    struct winsize ws{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0) {
        width = ws.ws_col;
        height = ws.ws_row;
        return;
    }
#endif

    width = 80;
    height = 24;
}

void TerminalHandler::setTerminalSize(int width, int height) {
    if (width <= 0 || height <= 0) return;

#ifdef _WIN32
    if (!isWindowsTerminal()) {
        CONSOLE_SCREEN_BUFFER_INFOEX currentScreenBufferInfo{};
        currentScreenBufferInfo.cbSize = sizeof(CONSOLE_SCREEN_BUFFER_INFOEX);
        if (!GetConsoleScreenBufferInfoEx(hConsoleOut, &currentScreenBufferInfo)) return;

        const COORD bufSize = currentScreenBufferInfo.dwSize;
        if (bufSize.X < width || bufSize.Y < height) {
            const COORD newDwSize = {
                static_cast<SHORT>(bufSize.X + (std::max)(0, width - bufSize.X)),
                static_cast<SHORT>(bufSize.Y + (std::max)(0, height - bufSize.Y))
            };
            SetConsoleScreenBufferSize(hConsoleOut, newDwSize);
        }

        const SMALL_RECT windowRect = {0, 0, static_cast<SHORT>(width - 1), static_cast<SHORT>(height - 1)};
        if (!SetConsoleWindowInfo(hConsoleOut, TRUE, &windowRect)) return;
    } else {
        const std::string str = "\x1b[8;" + std::to_string(height) + ";" + std::to_string(width) + "t";
        WriteConsoleA(hConsoleOut, str.c_str(), static_cast<DWORD>(str.size()), nullptr, nullptr);
    }
#elif defined(__linux__)
    const std::string str = "\x1b[8;" + std::to_string(height) + ";" + std::to_string(width) + "t";
    (void)write(STDOUT_FILENO, str.c_str(), str.size());
#endif
}

} // namespace termokit