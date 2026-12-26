#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>
#include "core/terminal.h"
#include "termokit_config.h"
#include "termokit_types.h"

#if TOK_HAS_GAMEPAD && defined(_WIN32)
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
#endif

namespace termokit {

constexpr size_t PULLING_BUFFER_CAPACITY = 256;
constexpr size_t PULLING_MASK = PULLING_BUFFER_CAPACITY - 1U;

// Lock-free SPSC ring buffer and platform input polling for keyboard, mouse, and gamepad.
class InputManager {
private:
    alignas(64) std::atomic<size_t> head{0};
    alignas(64) std::atomic<size_t> tail{0};

    alignas(64) std::array<KeyEvent, PULLING_BUFFER_CAPACITY> buffer{};
    std::vector<KeyEvent> drainBufferArr;
    std::vector<KeyEvent> m_transferBuffer;

    std::thread pullingThread;

    TerminalHandler& m_term;

#if TOK_HAS_MOUSE
    uint16_t mouseX = 0;
    uint16_t mouseY = 0;
    uint32_t prevMouseBtnsState = 0;

    std::atomic<int> mouseDeltaX{0};
    std::atomic<int> mouseDeltaY{0};
#endif

#if TOK_HAS_KEYBOARD
    KeysStates m_prevKbdStates;
#endif

#if TOK_HAS_GAMEPAD
    GamepadModel m_currentGamepad = GamepadModel::None;
    KeysStates m_prevGamepadStates;
#endif

#if TOK_HAS_KEYBOARD || TOK_HAS_MOUSE
    #if defined(__linux__)
    std::string m_linuxSeqBuf;
    #endif
#endif

#if TOK_HAS_KEYBOARD
    #if defined(__linux__)
    KeysStates m_linuxLegacyKeys;
    std::array<std::chrono::steady_clock::time_point, static_cast<size_t>(KeyboardKey::Count)> m_linuxKeyLastSeen{};
    bool m_kittySupported = false;
    #endif
#endif

#if TOK_HAS_GAMEPAD
    #ifdef _WIN32
    std::wstring m_savedDevPath;
    HANDLE m_savedHDevice = INVALID_HANDLE_VALUE;
    HANDLE m_savedHEvent = nullptr;
    OVERLAPPED m_savedOverlapped{};
    std::vector<uint8_t> m_savedReport;
    DWORD m_lastXInputPacket[4]{};

    void parseDs4(const std::vector<uint8_t>& report);
    void parseDualsense(const std::vector<uint8_t>& report);
    void parseSteamCtlr(const std::vector<uint8_t>& report);
    void closeSavedHidDevice();
    static uint32_t crc32DualsenseBt(const uint8_t* data, size_t len);
    #elif defined(__linux__)
    int m_linuxGamepadFd = -1;
    std::array<bool, 64> m_linuxAbsPresent{};
    std::array<int32_t, 64> m_linuxAbsMin{};
    std::array<int32_t, 64> m_linuxAbsMax{};
    bool m_linuxHasRumble = false;
    int m_linuxRumbleEffectId = -1;
    std::chrono::steady_clock::time_point m_linuxScanCooldown = std::chrono::steady_clock::now();
    #endif

    std::chrono::steady_clock::time_point m_gamepadRefreshVibration = std::chrono::steady_clock::now();

    std::array<float, 2> m_gamepadTriggers{{0.0f, 0.0f}};
    std::array<StickAxis, 2> m_gamepadSticks{{StickAxis{0.0f, 0.0f}, StickAxis{0.0f, 0.0f}}};

    std::atomic<float> m_gamepadVibrationM[2];
    std::array<float, 2> m_prevGamepadVibrationM{{-1.0f, -1.0f}};
#endif

#ifdef _WIN32
    #if TOK_HAS_MOUSE
    bool isFirstCaptureOn = true;
    bool isCaptured = false;
    bool needCapture = false;
    
    HWND rawMouseHwnd_ = nullptr;
    ATOM rawMouseClass_ = 0;
    bool rawMouseRegistered_ = false;
    bool mouseClipped_ = false;
    RECT prevClipRect_{};
    bool hadPrevClipRect_ = false;

    static LRESULT CALLBACK RawMouseWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
    void onRawMouseInput(HRAWINPUT hRawInput);
    bool createRawMouseWindow();
    void destroyRawMouseWindow();
    bool startMouseCapture(bool confineToTopLeftPixel = false);
    void stopMouseCapture();
    #endif
#endif

    void pullingCycle();

public:
    std::atomic<bool> pullRunning{false};

    explicit InputManager(TerminalHandler& term) : m_term(term) {
#if TOK_HAS_GAMEPAD
        m_gamepadVibrationM[0].store(0.0f, std::memory_order_relaxed);
        m_gamepadVibrationM[1].store(0.0f, std::memory_order_relaxed);
#endif
        drainBufferArr.reserve(PULLING_MASK);
        m_transferBuffer.reserve(PULLING_MASK);
    }

    ~InputManager() { 
        stopPulling(); 
        #ifdef _WIN32
            #if TOK_HAS_MOUSE
                destroyRawMouseWindow();
            #endif
        #endif
    }

    void startPulling() {
        if (pullRunning.load(std::memory_order_acquire)) return;
        pullRunning.store(true, std::memory_order_release);
        pullingThread = std::thread(&InputManager::pullingCycle, this);
    }

    void stopPulling() {
        if (!pullRunning.exchange(false, std::memory_order_acq_rel)) return;
        if (pullingThread.joinable()) {
            pullingThread.join();
        }
    }

    std::vector<KeyEvent>& drainBuffer() {
        drainBufferArr.clear();
        size_t t = tail.load(std::memory_order_relaxed);
        const size_t h = head.load(std::memory_order_acquire);

        while (t != h) {
            drainBufferArr.push_back(buffer[t]);
            t = (t + 1U) & PULLING_MASK;
        }

        tail.store(t, std::memory_order_release);
        return drainBufferArr;
    }

    void pullInput();

#if TOK_HAS_MOUSE
    void getMousePos(uint16_t& x, uint16_t& y) const noexcept {
        x = mouseX;
        y = mouseY;
    }

    void getMouseDeltaPos(int& x, int&y) noexcept{
        x = mouseDeltaX.exchange(0, std::memory_order_acq_rel);
        y = mouseDeltaY.exchange(std::memory_order_relaxed);
    }

    void setMouseCapture(bool c) noexcept{
        needCapture = c;
    }

#endif

#if TOK_HAS_GAMEPAD
    void getGamepadTrigger(GamepadTrigger trigger, float& state) const noexcept {
        state = m_gamepadTriggers[static_cast<size_t>(trigger)];
    }

    void getGamepadStick(GamepadStick stick, StickAxis& state) const noexcept {
        state = m_gamepadSticks[static_cast<size_t>(stick)];
    }

    void setGamepadVibration(GamepadMotor motor, float strength) noexcept {
        const float clamped = (std::max)(0.0f, (std::min)(strength, 1.0f));
        m_gamepadVibrationM[static_cast<size_t>(motor)].store(clamped, std::memory_order_relaxed);
    }

    float getGamepadVibration(GamepadMotor motor) const noexcept {
        return m_gamepadVibrationM[static_cast<size_t>(motor)].load(std::memory_order_relaxed);
    }

    void clearGamepadVibration(GamepadMotor motor) noexcept {
        m_gamepadVibrationM[static_cast<size_t>(motor)].store(0.0f, std::memory_order_relaxed);
    }

    void clearGamepadVibration() noexcept {
        m_gamepadVibrationM[0].store(0.0f, std::memory_order_relaxed);
        m_gamepadVibrationM[1].store(0.0f, std::memory_order_relaxed);
    }

    GamepadModel getGamepadModel() const noexcept { return m_currentGamepad; }
#endif

    std::vector<KeyEvent>& getInput() {
        pullInput();
        return m_transferBuffer;
    }
};

} // namespace termokit