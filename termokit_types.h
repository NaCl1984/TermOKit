#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <atomic>
#include <memory>
#include "uint4_t.h"

namespace termokit {

constexpr uint8_t MAX_DEVICES = 4;

struct MouseEvent;
enum class KeyboardKey : uint16_t;
enum class MouseKey : uint16_t;
enum class GamepadKey : uint16_t;

struct ColorRGB {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;

    constexpr ColorRGB() noexcept = default;
    constexpr ColorRGB(uint8_t r, uint8_t g, uint8_t b) noexcept : r(r), g(g), b(b) {}
};

struct ConBackChar {
    wchar_t ch;
    uint4_t fgIdx;
    uint4_t bgIdx;
};

enum class GamepadModel : uint8_t {
    None = 0,
    Dualshock4,
    Dualsense,
    Xbox,
    SteamController,
    Generic,
    Count
};

enum class GamepadMotor : uint8_t {
    Left,
    Right,
    Count
};

enum class InputDevice : uint8_t {
    None = 0,
    Keyboard,
    Mouse,
    Gamepad
};

struct Key {
    InputDevice device = InputDevice::None;
    uint16_t code = 0;

    constexpr Key() noexcept = default;

    constexpr Key(KeyboardKey k) noexcept
        : device(InputDevice::Keyboard), code(static_cast<uint16_t>(k)) {}

    constexpr Key(MouseKey k) noexcept
        : device(InputDevice::Mouse), code(static_cast<uint16_t>(k)) {}

    constexpr Key(GamepadKey k) noexcept
        : device(InputDevice::Gamepad), code(static_cast<uint16_t>(k)) {}

    constexpr bool isKeyboard() const noexcept { return device == InputDevice::Keyboard; }
    constexpr bool isMouse() const noexcept    { return device == InputDevice::Mouse; }
    constexpr bool isGamepad() const noexcept  { return device == InputDevice::Gamepad; }
};

struct KeysStates {
    uint64_t lo = 0;
    uint64_t hi = 0;

    inline void set(size_t idx, bool value) noexcept {
        if (idx > 127) return;
        if (idx < 64) {
            const uint64_t mask = 1ULL << idx;
            lo = value ? (lo | mask) : (lo & ~mask);
        } else {
            const uint64_t mask = 1ULL << (idx - 64);
            hi = value ? (hi | mask) : (hi & ~mask);
        }
    }

    inline void set(Key key, bool state) noexcept {
        set(key.code, state);
    }

    inline void set(KeysStates states) noexcept {
        lo = states.lo;
        hi = states.hi;
    }

    inline bool get(size_t idx) const noexcept {
        if (idx > 127) return false;
        if (idx < 64) {
            return (lo & (1ULL << idx)) != 0;
        }
        return (hi & (1ULL << (idx - 64))) != 0;
    }

    inline bool get(Key key) const noexcept {
        return get(key.code);
    }

    inline void clear() noexcept {
        lo = 0;
        hi = 0;
    }
};

// Bit layout: [0..1] device, [2..9] keyCode (0..255), [10] state (0/1).
struct KeyEvent {
    uint16_t raw_data = 0;

    constexpr KeyEvent() noexcept = default;
    constexpr explicit KeyEvent(const MouseEvent& ev) noexcept;

    constexpr KeyEvent(uint16_t device, uint16_t keyCode, bool state) noexcept
        : raw_data((device >= MAX_DEVICES || keyCode > 255U)
                       ? 0U
                       : static_cast<uint16_t>((static_cast<uint16_t>(state ? 1U : 0U) << 10) |
                                               ((keyCode & 0x00FFU) << 2) |
                                               (device & 0x0003U))) {}

    constexpr KeyEvent(InputDevice dev, Key key, bool state) noexcept
        : KeyEvent(static_cast<uint16_t>(dev), key.code, state) {}

    inline uint16_t& data() noexcept { return raw_data; }
    constexpr uint16_t getDevice() const noexcept { return raw_data & 0x0003U; }
    constexpr uint16_t getKeyCode() const noexcept { return static_cast<uint16_t>((raw_data >> 2) & 0x00FFU); }
    constexpr bool getState() const noexcept { return ((raw_data >> 10) & 0x0001U) != 0U; }
};

// Bit layout: [0..1] device, [2..3] keyCode (0..3), [4] state (0/1), [5..15] signed 11-bit scrollDelta [-1024..1023].
struct MouseEvent {
    uint16_t raw_data = 0;

    constexpr MouseEvent() noexcept = default;
    constexpr explicit MouseEvent(const KeyEvent& ev) noexcept : raw_data(ev.raw_data) {}

    constexpr MouseEvent(uint16_t device, uint16_t keyCode, bool state, int16_t scrollDelta) noexcept
        : raw_data((device >= MAX_DEVICES || keyCode > 3U || scrollDelta > 1023 || scrollDelta < -1024)
                       ? 0U
                       : static_cast<uint16_t>(
                             ((static_cast<uint16_t>(scrollDelta) & 0x07FFU) << 5) |
                             (static_cast<uint16_t>(state ? 1U : 0U) << 4) |
                             ((keyCode & 0x03U) << 2) |
                             (device & 0x03U))) {}

    inline uint16_t& data() noexcept { return raw_data; }
    constexpr uint16_t getDevice() const noexcept { return raw_data & 0x0003U; }
    constexpr uint16_t getKeyCode() const noexcept { return static_cast<uint16_t>((raw_data >> 2) & 0x03U); }
    constexpr bool getState() const noexcept { return ((raw_data >> 4) & 0x0001U) != 0U; }
    inline int16_t getScrollDelta() const noexcept {
        uint16_t val = static_cast<uint16_t>((raw_data >> 5) & 0x07FFU);
        if ((val & 0x0400U) != 0U) {
            val |= 0xF800U;
        }
        return static_cast<int16_t>(val);
    }
};

constexpr KeyEvent::KeyEvent(const MouseEvent& ev) noexcept : raw_data(ev.raw_data) {}

enum class KeyboardKey : uint16_t {
    A, B, C, D, E, F, G, H, I, J, K, L, M,
    N, O, P, Q, R, S, T, U, V, W, X, Y, Z,

    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,

    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12,

    Up, Down, Left, Right,

    Escape, Space, Shift, Ctrl, Alt, Tab, CapsLock, Enter, Backspace, Tilde,
    Insert, Delete, Home, End, PageUp, PageDown,

    Count
};

enum class MouseKey : uint16_t {
    Left,
    Right,
    Middle,
    Count
};

enum class GamepadKey : uint16_t {
    FaceDown,
    FaceRight,
    FaceLeft,
    FaceUp,

    LeftBumper,
    RightBumper,

    DpadUp,
    DpadDown,
    DpadLeft,
    DpadRight,

    LeftStickClick,
    RightStickClick,

    MenuStart,
    MenuBack,
    Guide,

    Count
};

enum class GamepadStick : uint16_t {
    Left,
    Right
};

enum class GamepadTrigger : uint16_t {
    Left,
    Right
};

struct StickAxis {
    float x = 0.0f;
    float y = 0.0f;

    constexpr StickAxis() noexcept = default;
    constexpr StickAxis(float x, float y) noexcept : x(x), y(y) {}
};

enum class AudioSampleFormat : uint8_t{
    None = 0,
    Uint8,
    Int16,
    Float32
};

enum class AudioChannelLayout : uint8_t {
    None = 0,
    Mono = 1 << 2,
    Stereo = 2 << 2
};


enum class AudioSampleRate : uint8_t {
    None = 0,
    Hz8000  = 1 << 4,
    Hz16000 = 2 << 4,
    Hz22050 = 3 << 4,
    Hz24000 = 4 << 4,
    Hz44100 = 5 << 4,
    Hz48000 = 6 << 4
};

// Bit layout: [0..1] sample format, [2..3] channel layout, [4..7] sample rate 
struct AudioFormat{
    uint8_t rawData = 0;

    constexpr AudioFormat() = default;
    AudioFormat(AudioSampleRate rate, AudioSampleFormat format, AudioChannelLayout channels) noexcept{
        rawData = static_cast<uint8_t>(rate) | static_cast<uint8_t>(format) | static_cast<uint8_t>(channels);
    }
    constexpr AudioSampleRate getSampleRate() const noexcept {
        return static_cast<AudioSampleRate>(rawData & 0xF0);
    }
    constexpr AudioSampleFormat getSampleFormat() const noexcept {
        return static_cast<AudioSampleFormat>(rawData & 0x03);
    }
    constexpr AudioChannelLayout getChannelLayout() const noexcept {
        return static_cast<AudioChannelLayout>(rawData & 0x0C);
    }
};

struct AudioPacket {
    const uint8_t* data = nullptr;
    size_t size_bytes = 0;
    std::weak_ptr<std::atomic<bool>> done{};

    AudioPacket() = default;

    AudioPacket(const uint8_t* src,
                size_t bytes,
                std::weak_ptr<std::atomic<bool>> done_flag = {}) noexcept
        : data(src),
          size_bytes(bytes),
          done(std::move(done_flag)) {}

    AudioPacket(const AudioPacket&) = delete;
    AudioPacket& operator=(const AudioPacket&) = delete;

    AudioPacket(AudioPacket&& other) noexcept
        : data(other.data),
          size_bytes(other.size_bytes),
          done(std::move(other.done)) {
        other.data = nullptr;
        other.size_bytes = 0;
    }

    AudioPacket& operator=(AudioPacket&& other) noexcept {
        if (this != &other) {
            data = other.data;
            size_bytes = other.size_bytes;
            done = std::move(other.done);
            other.data = nullptr;
            other.size_bytes = 0;
        }
        return *this;
    }

    void markDone() const noexcept {
        if (auto sp = done.lock()) {
            sp->store(true, std::memory_order_release);
        }
    }
};

static const std::array<ColorRGB, 16> CONBACK_DEFAULT_PALETTE = {{
    {0, 0, 0}, {128, 0, 0}, {0, 128, 0}, {128, 128, 0},
    {0, 0, 128}, {128, 0, 128}, {0, 128, 128}, {192, 192, 192},
    {128, 128, 128}, {255, 0, 0}, {0, 255, 0}, {255, 255, 0},
    {0, 0, 255}, {255, 0, 255}, {0, 255, 255}, {255, 255, 255}
}};

struct Config {
    std::array<ColorRGB, 16> palette = CONBACK_DEFAULT_PALETTE;
    bool cursorVisibility = true;
};

} // namespace termokit