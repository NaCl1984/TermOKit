#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>
#include "termokit_config.h"
#include <atomic>

#if defined(__has_include)
    #if __has_include("termokit_utils.h")
        #include "termokit_utils.h"
    #endif

    #if __has_include("core/terminal.h")
        #include "core/terminal.h"
    #else
        #error "TermOKit: core/terminal.h required."
    #endif

    #if (TOK_HAS_KEYBOARD || TOK_HAS_MOUSE || TOK_HAS_GAMEPAD)
        #if __has_include("input/InputManager.h")
            #include "input/InputManager.h"
        #else
            #error "TermOKit: InputManager.h required."
        #endif
    #endif

    #if TOK_HAS_RENDERER
        #include "render/renderer.h"
    #endif

    #if TOK_HAS_KEYBOARD
        #include "input/keyboard.h"
    #endif

    #if TOK_HAS_MOUSE
        #include "input/mouse.h"
    #endif

    #if TOK_HAS_GAMEPAD
        #include "input/gamepad.h"
    #endif

    #if TOK_HAS_AUDIO
        #include "audio/audioHandler.h"
    #endif
#else
    #include "core/terminal.h"
    #include "input/InputManager.h"
    #include "render/renderer.h"
    #include "input/keyboard.h"
    #include "input/mouse.h"
    #include "input/gamepad.h"
    #include "audio/audioHandler.h"
#endif


namespace termokit {

class ConsoleBackend {
private:

    TerminalHandler term;

#if (TOK_HAS_KEYBOARD || TOK_HAS_MOUSE || TOK_HAS_GAMEPAD)    
    InputManager inmng{term};
#endif

#if TOK_HAS_RENDERER
    RenderHandler renderer{term};
#endif

#if TOK_HAS_KEYBOARD
    KeyboardHandler kbd{term};
#endif

#if TOK_HAS_MOUSE
    MouseHandler mouse{term};
#endif

#if TOK_HAS_GAMEPAD
    GamepadHandler gmpd{term};
#endif

#if TOK_HAS_AUDIO
    AudioHandler audio;
#endif

#if TOK_HAS_MOUSE    
    std::function<void(int16_t)> mouseScrollCallback;
#endif

#if (TOK_HAS_KEYBOARD || TOK_HAS_MOUSE || TOK_HAS_GAMEPAD)
    static constexpr size_t KBD_COUNT = static_cast<size_t>(KeyboardKey::Count);
    static constexpr size_t MOUSE_COUNT = static_cast<size_t>(MouseKey::Count);
    static constexpr size_t GAMEPAD_COUNT = static_cast<size_t>(GamepadKey::Count);
    static constexpr size_t TOTAL_KEYS = KBD_COUNT + MOUSE_COUNT + GAMEPAD_COUNT;

    struct PressOnlyCallback {
        std::function<void()> fn;
        void operator()(bool pressed) {
            if (pressed && fn) {
                fn();
            }
        }
    };    

    std::array<std::function<void(bool)>, TOTAL_KEYS> keyCallbacks{};

    static size_t toIndex(Key key) noexcept {
        if (key.isKeyboard()) {
            return static_cast<size_t>(key.code);
        }
        if (key.isMouse()) {
            return KBD_COUNT + static_cast<size_t>(key.code);
        }
        if (key.isGamepad()) {
            return KBD_COUNT + MOUSE_COUNT + static_cast<size_t>(key.code);
        }
        return TOTAL_KEYS;
    }
#endif

public:
    // Terminal lifecycle and state
    void init(const Config& config) { term.init(config); }
    void init() { term.init(); }
    void shutdown() {
        #if (TOK_HAS_KEYBOARD || TOK_HAS_MOUSE || TOK_HAS_GAMEPAD)
            inmng.stopPulling();
        #endif
        #if TOK_HAS_AUDIO
            audio.stopCurrent();
            audio.stopThread();
        #endif
        term.shutdown();
    }

    void clearScreen() { term.clearScreen(); }
    void getTerminalSize(int& width, int& height) { term.getTerminalSize(width, height); }
    void setTerminalSize(int width, int height) { term.setTerminalSize(width, height); }
    void setPalette(const std::array<ColorRGB, 16>& palette) { term.setPalette(palette); }
    void setFgColorIndex(uint4_t fgIdx) { term.setFgColorIndex(fgIdx); }
    void setBgColorIndex(uint4_t bgIdx) { term.setBgColorIndex(bgIdx); }
    void setCursorPos(int x, int y) { term.setCursorPos(x, y); }
    void setCursorVisibility(bool visibility) { term.setCursorVisibility(visibility); }

    // Renderer facade
#if TOK_HAS_RENDERER
    void printStr(const char* str) { renderer.printStr(str); }
    void printStr(const char* str, int cursorPosX, int cursorPosY) { renderer.printStr(str, cursorPosX, cursorPosY); }
    void printStr(const char32_t* str) { renderer.printStr(str); }
    void printStr(const char32_t* str, int cursorPosX, int cursorPosY) { renderer.printStr(str, cursorPosX, cursorPosY); }
    void printStr16Colors(const std::vector<ConBackChar>& str) { renderer.printStr16Colors(str); }
    void printStr16Colors(const std::vector<ConBackChar>& str, int cursorPosX, int cursorPosY) { renderer.printStr16Colors(str, cursorPosX, cursorPosY); }
#endif

    // Shared input state queries

#if (TOK_HAS_KEYBOARD || TOK_HAS_MOUSE || TOK_HAS_GAMEPAD)
    bool isKeyPressed(Key key) {
#if TOK_HAS_KEYBOARD
        if (key.isKeyboard()) return kbd.isKeyPressed(static_cast<KeyboardKey>(key.code));
#endif
#if TOK_HAS_MOUSE
        if (key.isMouse()) return mouse.isKeyPressed(static_cast<MouseKey>(key.code));
#endif
#if TOK_HAS_GAMEPAD
        if (key.isGamepad()) return gmpd.isKeyPressed(static_cast<GamepadKey>(key.code));
#endif
        (void)key;
        return false;
    }

    bool isKeyReleased(Key key) {
#if TOK_HAS_KEYBOARD
        if (key.isKeyboard()) return kbd.isKeyReleased(static_cast<KeyboardKey>(key.code));
#endif
#if TOK_HAS_MOUSE
        if (key.isMouse()) return mouse.isKeyReleased(static_cast<MouseKey>(key.code));
#endif
#if TOK_HAS_GAMEPAD
        if (key.isGamepad()) return gmpd.isKeyReleased(static_cast<GamepadKey>(key.code));
#endif
        (void)key;
        return false;
    }

    bool isKeyJustPressed(Key key) {
#if TOK_HAS_KEYBOARD
        if (key.isKeyboard()) return kbd.isKeyJustPressed(static_cast<KeyboardKey>(key.code));
#endif
#if TOK_HAS_MOUSE
        if (key.isMouse()) return mouse.isKeyJustPressed(static_cast<MouseKey>(key.code));
#endif
#if TOK_HAS_GAMEPAD
        if (key.isGamepad()) return gmpd.isKeyJustPressed(static_cast<GamepadKey>(key.code));
#endif
        (void)key;
        return false;
    }

    bool isKeyJustReleased(Key key) {
#if TOK_HAS_KEYBOARD
        if (key.isKeyboard()) return kbd.isKeyJustReleased(static_cast<KeyboardKey>(key.code));
#endif
#if TOK_HAS_MOUSE
        if (key.isMouse()) return mouse.isKeyJustReleased(static_cast<MouseKey>(key.code));
#endif
#if TOK_HAS_GAMEPAD
        if (key.isGamepad()) return gmpd.isKeyJustReleased(static_cast<GamepadKey>(key.code));
#endif
        (void)key;
        return false;
    }

    void updateInput() {
#if TOK_HAS_KEYBOARD
        kbd.updateInput();
#endif
#if TOK_HAS_MOUSE
        mouse.updateInput();
#endif
#if TOK_HAS_GAMEPAD
        gmpd.updateInput();
#endif

#ifdef _WIN32
        const bool hasFocus = TerminalHandler::IsConsoleInFocus();
#else
        const bool hasFocus = true;
#endif

        std::vector<KeyEvent>& events = inmng.pullRunning ? inmng.drainBuffer() : inmng.getInput();

        for (KeyEvent& ev : events) {
            const uint16_t dev = ev.getDevice();
            const uint16_t code = ev.getKeyCode();

#if TOK_HAS_KEYBOARD
            if (dev == static_cast<uint16_t>(InputDevice::Keyboard)) {
                if (hasFocus && code < KBD_COUNT && keyCallbacks[code]) {
                    keyCallbacks[code](ev.getState());
                }
                kbd.updateKey(ev);
                continue;
            }
#endif

#if TOK_HAS_MOUSE
            if (dev == static_cast<uint16_t>(InputDevice::Mouse)) {
                MouseEvent msEv(ev);
                if (hasFocus && msEv.getKeyCode() < MOUSE_COUNT) {
                    const size_t idx = KBD_COUNT + static_cast<size_t>(msEv.getKeyCode());
                    if (keyCallbacks[idx]) {
                        keyCallbacks[idx](msEv.getState());
                    }
                }
                if (hasFocus && msEv.getScrollDelta() != 0 && mouseScrollCallback) {
                    mouseScrollCallback(msEv.getScrollDelta());
                }
                mouse.updateKey(msEv);
                continue;
            }
#endif

#if TOK_HAS_GAMEPAD
            if (dev == static_cast<uint16_t>(InputDevice::Gamepad)) {
                if (hasFocus && code < GAMEPAD_COUNT) {
                    const size_t idx = KBD_COUNT + MOUSE_COUNT + static_cast<size_t>(code);
                    if (keyCallbacks[idx]) {
                        keyCallbacks[idx](ev.getState());
                    }
                }
                gmpd.updateKey(ev);
                continue;
            }
#endif
            (void)code;
        }
    }

    void runPollingThread() { inmng.startPulling(); }
    void stopPollingThread() { inmng.stopPulling(); }

    void setKeyCallback(Key key, std::function<void(bool)> func) {
        const size_t idx = toIndex(key);
        if (idx < TOTAL_KEYS) {
            keyCallbacks[idx] = std::move(func);
        }
    }

    void setKeyCallback(Key key, std::function<void()> func) {
        PressOnlyCallback wrapper{std::move(func)};
        setKeyCallback(key, std::function<void(bool)>(wrapper));
    }

    void clearKeyCallback(Key key) {
        const size_t idx = toIndex(key);
        if (idx < TOTAL_KEYS) {
            keyCallbacks[idx] = nullptr;
        }
    }
#endif

    // Mouse helpers
#if TOK_HAS_MOUSE
    void getMousePosition(uint16_t& x, uint16_t& y) { inmng.getMousePos(x, y); }
    void setMouseScrollCallback(std::function<void(int16_t)> func) { mouseScrollCallback = std::move(func); }
    void clearMouseScrollCallback() { mouseScrollCallback = nullptr; }
    void setMouseCapture(bool c){
        inmng.setMouseCapture(c);
    }
    void getMousePosDelta(int64_t& dx, int64_t& dy){
        inmng.getMouseDeltaPos(dx, dy);
    }
#endif

    // Gamepad helpers
#if TOK_HAS_GAMEPAD
    void getGamepadStick(GamepadStick stick, StickAxis& state) {
#ifdef _WIN32
        if (!TerminalHandler::IsConsoleInFocus()) return;
#endif
        inmng.getGamepadStick(stick, state);
    }

    void getGamepadTrigger(GamepadTrigger trigger, float& state) {
#ifdef _WIN32
        if (!TerminalHandler::IsConsoleInFocus()) return;
#endif
        inmng.getGamepadTrigger(trigger, state);
    }

    void setGamepadVibration(GamepadMotor motor, float strength) { inmng.setGamepadVibration(motor, strength); }
    float getGamepadVibrationStrength(GamepadMotor motor) { return inmng.getGamepadVibration(motor); }
    void clearGamepadVibration() { inmng.clearGamepadVibration(); }
    void clearGamepadVibration(GamepadMotor motor) { inmng.clearGamepadVibration(motor); }
    GamepadModel getCurrentGamepadMode() { return inmng.getGamepadModel(); }
#endif

    // Audio facade
#if TOK_HAS_AUDIO
    void runAudioThread() { audio.runThread(); }
    void stopAudioThread() { audio.stopThread(); }
    bool playAudio(const uint8_t* audioData, size_t dataSizeInBytes, std::weak_ptr<std::atomic<bool>> done) { return audio.play(audioData, dataSizeInBytes, std::move(done)); }
    void stopCurrentAudio() { audio.stopCurrent(); }
    AudioFormat getSystemAudioFormat() { return audio.getAudioFormat(); }
#endif

};

} // namespace termokit

namespace tok = termokit;