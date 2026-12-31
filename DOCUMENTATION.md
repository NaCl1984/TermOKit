# TermOKit API Documentation

TermOKit is a C++ terminal backend library (`namespace termokit`, alias `namespace tok`) providing terminal control, rendering, keyboard/mouse/gamepad input handling, and audio playback through the `termokit::ConsoleBackend` facade.

## Supported Platforms & Internal Macros

### Supported Platforms

* **Windows:** `conhost` and Windows Terminal (WT).

* **Linux:** Legacy terminals and terminals with KKP (Kitty Keyboard Protocol) support.

### Internal Configuration Macros

The following macros are declared in `termokit_config.h` and used internally to conditionally compile subsystems. They are **for internal library use only** and must not be renamed or redefined by user code:

* `TOK_HAS_RENDERER`

* `TOK_HAS_KEYBOARD`

* `TOK_HAS_MOUSE`

* `TOK_HAS_GAMEPAD`

* `TOK_HAS_AUDIO`

## Public API: `termokit::ConsoleBackend`

Include `termokit.h` to use `termokit::ConsoleBackend` (also accessible as `tok::ConsoleBackend`).

### Terminal Lifecycle & State

#### `void init(const Config& config)`

#### `void init()`

Initializes the required terminal mode. Most library functions will not work unless `init` has been called.

* **Thread safety & idempotency:** Protected by an atomic lock against re-initialization, so it is safe to call multiple times (including from different threads).

#### `void shutdown()`

Stops the input polling thread (if enabled), stops current audio and the audio thread (if enabled), and shuts down the terminal handler.

* **Behavior:** Also invoked automatically in the `ConsoleBackend` destructor, though you may call it explicitly when you want deterministic cleanup before the object goes out of scope.

* **Thread safety & idempotency:** Protected by an atomic lock against repeated calls.

#### `void clearScreen()`

Clears the terminal screen.

#### `void getTerminalSize(int& width, int& height)`

Writes the current terminal dimensions (in character cells) to `width` and `height`.

#### `void setTerminalSize(int width, int height)`

Sets the terminal window size in character cells.

#### `void setPalette(const std::array<ColorRGB, 16>& palette)`

Sets the 16-color terminal palette. Each `ColorRGB` entry uses 8-bit `r`, `g`, and `b` channels.

#### `void setFgColorIndex(uint4_t fgIdx)`

Sets the active foreground color using a 4-bit palette index (`0`–`15`).

#### `void setBgColorIndex(uint4_t bgIdx)`

Sets the active background color using a 4-bit palette index (`0`–`15`).

#### `void setCursorPos(int x, int y)`

Moves the cursor to `(x, y)`.

#### `void setCursorVisibility(bool visibility)`

Shows (`true`) or hides (`false`) the terminal cursor.

### Renderer Facade

*Available when `TOK_HAS_RENDERER` is enabled.*

#### `void printStr(const char* str)`

Prints a null-terminated C-string at the current cursor position.

#### `void printStr(const char* str, int cursorPosX, int cursorPosY)`

Prints a null-terminated C-string starting at `(cursorPosX, cursorPosY)`.

#### `void printStr(const char32_t* str)`

Prints a null-terminated UTF-32 string (full Unicode range `U+0000`–`U+10FFFF`) at the current cursor position.

* **Encoding behavior:** On Windows, code points above `U+FFFF` are encoded as UTF-16 surrogate pairs for `WriteConsoleW`. On Linux, code points are encoded as UTF-8. Invalid code points (`> U+10FFFF` or lone surrogates `U+D800`–`U+DFFF`) are replaced with `U+FFFD`.

#### `void printStr(const char32_t* str, int cursorPosX, int cursorPosY)`

Prints a null-terminated UTF-32 string starting at `(cursorPosX, cursorPosY)`.

#### `void printStr16Colors(const std::vector<ConBackChar>& str)`

Prints a sequence of characters with per-character 4-bit foreground and background palette indices.

#### `void printStr16Colors(const std::vector<ConBackChar>& str, int cursorPosX, int cursorPosY)`

Prints a sequence of 16-color characters starting at `(cursorPosX, cursorPosY)`.

### Shared Input State Queries & Polling

*Available when any of `TOK_HAS_KEYBOARD`, `TOK_HAS_MOUSE`, or `TOK_HAS_GAMEPAD` is enabled.*

#### `bool isKeyPressed(Key key)`

Returns `true` if `key` is currently pressed (or `false` if the corresponding device subsystem is disabled).

#### `bool isKeyReleased(Key key)`

Returns `true` if `key` is currently released.

#### `bool isKeyJustPressed(Key key)`

Returns `true` if `key` transitioned to the pressed state on the latest `updateInput()` call.

#### `bool isKeyJustReleased(Key key)`

Returns `true` if `key` transitioned to the released state on the latest `updateInput()` call.

#### `void updateInput()`

Advances input state and dispatches queued events (from the polling thread buffer if running, or directly via `getInput()` otherwise) to registered key and scroll callbacks.

* **Window focus behavior:** Keyboard and mouse input/callbacks only work when the terminal window is in focus on both Windows and Linux. On Linux, this is handled by the window server (which does not send terminal input when the window is unfocused), while on Windows an explicit console focus check function is used.

* **Gamepad parity note:** On Linux, there is no separate window focus check for gamepad callbacks because gamepad input is not read through the terminal.

* Safe to call immediately after `runPollingThread()`; at most, the first few cycles may receive no input.

#### `void runPollingThread()`

Starts the background input polling thread.

* **Thread safety & idempotency:** Protected by an atomic lock so the polling thread is only started once regardless of how many times this method is called.

#### `void stopPollingThread()`

Sets an atomic flag read by the polling thread so it stops itself, then joins the thread.

* **Thread safety & idempotency:** Protected by an atomic lock against repeated calls.

#### `void setKeyCallback(Key key, std::function<void(bool)> func)`

Registers a callback for `key`. The boolean argument is the key state (`true` for pressed, `false` for released).

#### `void setKeyCallback(Key key, std::function<void()> func)`

Registers a callback invoked only when `key` is pressed.

#### `void clearKeyCallback(Key key)`

Removes any registered callback for `key`.

### Mouse Helpers

*Available when `TOK_HAS_MOUSE` is enabled.*

#### `void getMousePosition(uint16_t& x, uint16_t& y)`

Returns the mouse position in terminal character cells, measured from the top-left corner.

#### `void setMouseScrollCallback(std::function<void(int16_t)> func)`

Registers a callback for mouse wheel scroll events. The argument is the normalized scroll delta (baseline `±1`, though some mice/systems may report larger values).

#### `void clearMouseScrollCallback()`

Removes the registered mouse scroll callback.
#### `void setMouseCapture(bool c) noexcept`

Requests enabling (`true`) or disabling (`false`) relative mouse capture for 3D camera/view control. If capture cannot be acquired, this is a silent no-op.

When enabled, locks the cursor, enables unbounded relative motion, and prevents clicks from passing through to other windows. Losing focus on the terminal window disables capture; restoring focus re-enables it.

- **Windows:** Locks the cursor at `(0, 0)` without hiding it (due to the current implementation) and does not restore the previous cursor position when capture is disabled.
- **Linux / X11:** Focus-restore behavior is untested on Linux; X11 handling is not guaranteed.
- **Wayland:** Not targeted by the current capture design; support is not guaranteed.

> During testing on Linux/X11 (`XI_RawMotion`), problematic behavior was observed on certain virtualized/integrated pointer devices — specifically **VirtualBox mouse integration** (reporting large scaled/non-pixel values in `raw_values` instead of relative deltas) and configurations where secondary slave pointers (such as `ImExPS/2 Generic Explorer Mouse` under VM integration) emit button events without `XI_RawMotion`. No fallback is implemented for these cases.

#### `void getMousePosDelta(int64_t& dx, int64_t& dy)`

Reads and resets to `0` the accumulated relative mouse movement deltas since the previous call.

Values are unnormalized across systems due to OS settings, DPI, and polling rate. You can implement a sensitivity settings system on the client side.

### Gamepad Helpers

*Available when `TOK_HAS_GAMEPAD` is enabled.*

#### `void getGamepadStick(GamepadStick stick, StickAxis& state)`

Reads the normalized stick axes (`x`, `y` in range `[-1.0, 1.0]`). On Windows (`_WIN32`), returns immediately without updating `state` if the console is not in focus.

#### `void getGamepadTrigger(GamepadTrigger trigger, float& state)`

Reads the normalized trigger value (range `[0.0, 1.0]`). On Windows (`_WIN32`), returns immediately without updating `state` if the console is not in focus.

#### `void setGamepadVibration(GamepadMotor motor, float strength)`

Sets vibration strength for `motor` using a normalized value in range `[0.0, 1.0]`.

#### `float getGamepadVibrationStrength(GamepadMotor motor)`

Returns the current vibration strength for `motor` (range `[0.0, 1.0]`).

#### `void clearGamepadVibration()`

Clears vibration on all gamepad motors.

#### `void clearGamepadVibration(GamepadMotor motor)`

Clears vibration on the specified `motor`.

#### `GamepadModel getCurrentGamepadMode()`

Returns the detected `GamepadModel`.

### Audio Facade

*Available when `TOK_HAS_AUDIO` is enabled.*

The audio thread plays submitted packets in FIFO order.

#### `void runAudioThread()`

Starts the background audio thread.

#### `void stopAudioThread()`

Stops the background audio thread.

#### `bool playAudio(const uint8_t* audioData, size_t dataSizeInBytes, std::weak_ptr<std::atomic<bool>> done)`

Queues raw audio data for playback in FIFO order.

* **Format:** `audioData` must already be converted to the system format returned by `getSystemAudioFormat()` (either manually or using `termokit::utils::convertAudioFormat`).

* **Lifetime:** The memory pointed to by `audioData` must remain valid while it is being used by the audio thread.

* **Completion tracking:** `done` is a `std::weak_ptr<std::atomic<bool>>` set to `true` once the audio thread finishes using the buffer, allowing client code to know when it is safe to free or overwrite `audioData`.

#### `void stopCurrentAudio()`

Stops the currently playing audio.

#### `AudioFormat getSystemAudioFormat()`

Returns the system `AudioFormat` expected by `playAudio()`.

## Public Types (`termokit_types.h`)

### General & Rendering Types

* **`uint4_t`**: Stored as `uint8_t` masked with `0x0F` (representing a 4-bit unsigned value `0`–`15`).

* **`ColorRGB`**: 8-bit per-channel RGB color.

  * Fields: `uint8_t r = 0;`, `uint8_t g = 0;`, `uint8_t b = 0;`

  * Constructors: `ColorRGB()`, `ColorRGB(uint8_t r, uint8_t g, uint8_t b)`

* **`ConBackChar`**: Character cell with 4-bit foreground and background palette indices.

  * Fields: `wchar_t ch;`, `uint4_t fgIdx;`, `uint4_t bgIdx;`

* **`CONBACK_DEFAULT_PALETTE`**: `static const std::array<ColorRGB, 16>` defining the default 16-color palette.

* **`Config`**: Terminal initialization configuration.

  * `std::array<ColorRGB, 16> palette = CONBACK_DEFAULT_PALETTE;` 

  * `bool cursorVisibility = true;`

### Input Types

* **`InputDevice`**: `enum class InputDevice : uint8_t`

  * Values: `None = 0`, `Keyboard`, `Mouse`, `Gamepad`

* **`Key`**: Unified wrapper for keyboard, mouse, and gamepad keys.

  * Fields: `InputDevice device = InputDevice::None;`, `uint16_t code = 0;`

  * Implicit constructors from `KeyboardKey`, `MouseKey`, and `GamepadKey`

  * Helpers: `bool isKeyboard() const noexcept`, `bool isMouse() const noexcept`, `bool isGamepad() const noexcept`

* **`KeyboardKey`**: `enum class KeyboardKey : uint16_t`

  * Letters: `A`–`Z`

  * Digits: `Num0`–`Num9`

  * Function keys: `F1`–`F12`

  * Arrows: `Up`, `Down`, `Left`, `Right`

  * Control/navigation: `Escape`, `Space`, `Shift`, `Ctrl`, `Alt`, `Tab`, `CapsLock`, `Enter`, `Backspace`, `Tilde`, `Insert`, `Delete`, `Home`, `End`, `PageUp`, `PageDown`

  * Sentinel: `Count`

* **`MouseKey`**: `enum class MouseKey : uint16_t`

  * Values: `Left`, `Right`, `Middle`, `Count`

* **`GamepadKey`**: `enum class GamepadKey : uint16_t`

  * Face buttons: `FaceDown`, `FaceRight`, `FaceLeft`, `FaceUp`

  * Bumpers: `LeftBumper`, `RightBumper`

  * D-pad: `DpadUp`, `DpadDown`, `DpadLeft`, `DpadRight`

  * Stick clicks: `LeftStickClick`, `RightStickClick`

  * System/menu: `MenuStart`, `MenuBack`, `Guide`

  * Sentinel: `Count`

* **`GamepadModel`**: `enum class GamepadModel : uint8_t`

  * Values: `None = 0`, `Dualshock4`, `Dualsense`, `Xbox`, `SteamController`, `Generic`, `Count`

* **`GamepadMotor`**: `enum class GamepadMotor : uint8_t`

  * Values: `Left`, `Right`, `Count`

* **`GamepadStick`**: `enum class GamepadStick : uint16_t`

  * Values: `Left`, `Right`

* **`GamepadTrigger`**: `enum class GamepadTrigger : uint16_t`

  * Values: `Left`, `Right`

* **`StickAxis`**: Normalized 2D stick position (`[-1.0, 1.0]`).

  * Fields: `float x = 0.0f;`, `float y = 0.0f;`

  * Constructors: `StickAxis()`, `StickAxis(float x, float y)`

### Audio Types

* **`AudioSampleFormat`**: `enum class AudioSampleFormat : uint8_t`

  * Values: `None = 0`, `Uint8`, `Int16`, `Float32`

* **`AudioChannelLayout`**: `enum class AudioChannelLayout : uint8_t`

  * Values: `None = 0`, `Mono = 1 << 2`, `Stereo = 2 << 2`

* **`AudioSampleRate`**: `enum class AudioSampleRate : uint8_t`

  * Values: `None = 0`, `Hz8000`, `Hz16000`, `Hz22050`, `Hz24000`, `Hz44100`, `Hz48000`

* **`AudioFormat`**: Packed 8-bit descriptor (`[0..1]` sample format, `[2..3]` channel layout, `[4..7]` sample rate).

  * Constructors: `AudioFormat()`, `AudioFormat(AudioSampleRate rate, AudioSampleFormat format, AudioChannelLayout channels)`

  * Accessors: `getSampleRate()`, `getSampleFormat()`, `getChannelLayout()`

## Utility Functions (`termokit_utils.h`)

All helpers live in `namespace termokit::utils`.

### ANSI Color Escape Helpers

#### `std::string fgclr(uint4_t paletteIdx)`

Returns the ANSI 256-color escape sequence `\x1b[38;5;<paletteIdx>m` for the foreground.

#### `std::string bgclr(uint4_t paletteIdx)`

Returns the ANSI 256-color escape sequence `\x1b[48;5;<paletteIdx>m` for the background.

#### `std::string fgclr(ColorRGB rgb)`

Returns the ANSI truecolor escape sequence `\x1b[38;2;<r>;<g>;<b>m` for the foreground.

#### `std::string bgclr(ColorRGB rgb)`

Returns the ANSI truecolor escape sequence `\x1b[48;2;<r>;<g>;<b>m` for the background.

#### `std::string resetClr()`

Returns `"\x1b[0m"`.

### Audio Helpers

#### `size_t sampleBytes(AudioFormat f) noexcept`

Returns bytes per sample (`1` for `Uint8`, `2` for `Int16`, `4` for `Float32`, `0` otherwise).

#### `size_t channelCount(AudioFormat f) noexcept`

Returns number of channels (`1` for `Mono`, `2` for `Stereo`, `0` otherwise).

#### `uint64_t sampleRateHz(AudioFormat f) noexcept`

Returns the sample rate in Hz (`8000`, `16000`, `22050`, `24000`, `44100`, `48000`, or `0` otherwise).

#### `size_t calcAudioConvertSize(size_t srcSize, AudioFormat srcFormat, AudioFormat destFormat) noexcept`

Calculates the required destination buffer size in bytes to convert `srcSize` bytes of audio from `srcFormat` to `destFormat`. Returns `0` if `srcSize == 0` or either format contains an invalid/zero field.

#### `void convertAudioFormat(const uint8_t* src, size_t srcSize, AudioFormat srcFormat, uint8_t* dest, size_t destSize, AudioFormat destFormat) noexcept`

Converts raw PCM audio from `srcFormat` to `destFormat` (supporting sample format conversion, mono/stereo channel conversion, and linear resampling across sample rates). Does nothing if pointers are null, sizes are zero, or `destSize < calcAudioConvertSize(...)`.