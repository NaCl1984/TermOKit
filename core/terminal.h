#pragma once

#include <array>
#include <string>
#include "termokit_types.h"
#include "uint4_t.h"

#ifdef _WIN32
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
#elif defined(__linux__)
    #include <termios.h>
    #include <unistd.h>
    #include <sys/ioctl.h>
#endif

namespace termokit {

class TerminalHandler {
public:
    static constexpr uint8_t DEFAULT_FG_IDX = 15;
    static constexpr uint8_t DEFAULT_BG_IDX = 0;

    std::array<ColorRGB, 16> m_palette = CONBACK_DEFAULT_PALETTE;
    uint4_t m_fgIdx = uint4_t(DEFAULT_FG_IDX);
    uint4_t m_bgIdx = uint4_t(DEFAULT_BG_IDX);

    std::atomic<bool> m_hasInit{false};

#ifdef _WIN32
    HANDLE hConsoleOut = INVALID_HANDLE_VALUE;
    HANDLE hConsoleIn = INVALID_HANDLE_VALUE;
    CONSOLE_SCREEN_BUFFER_INFOEX originalConsoleInfo{};
    DWORD originalOutMode = 0;
    DWORD originalInMode = 0;
    WORD m_originalTextAttr = 0;
    int m_baseWinHeight = 0;

    static bool IsConsoleInFocus();
    static bool isWindowsTerminal();
    bool setBufferInfo(CONSOLE_SCREEN_BUFFER_INFOEX& info);
#elif defined(__linux__)
    struct termios orig_termios{};
#endif

    void init(const Config& config);
    void init();
    void shutdown();

    void clearScreen();
    void getTerminalSize(int& width, int& height);
    void setTerminalSize(int width, int height);

    void setPalette(const std::array<ColorRGB, 16>& palette);
    void setFgColorIndex(uint4_t fgIdx);
    void setBgColorIndex(uint4_t bgIdx);

    void setCursorPos(int x, int y);
    void setCursorVisibility(bool visibility);
};

} // namespace termokit