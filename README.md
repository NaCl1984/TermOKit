# TermOKit

**Build terminal games and interactive TUIs in C++ with key press/release events, mouse, gamepad and audio on Windows and Linux.**

TermOKit is a C++11 static library that puts terminal control, rendering, input and audio behind one class: `tok::ConsoleBackend`.

<!-- Add a demo GIF here: ![TermOKit demo](docs/demo.gif) -->

## Why TermOKit?

* **Real key states:** pressed, released, just pressed and just released, plus callbacks.
* **Gamepad support:** sticks, triggers, buttons and vibration (DualShock 4, DualSense, Xbox and generic models).
* **Mouse:** position, buttons, scroll wheel and relative capture for 3D camera control.
* **Rendering:** plain, UTF-32 (full Unicode range) and 16-color strings, with a configurable RGB palette.
* **Audio:** queued raw PCM playback with format conversion and resampling helpers.

## Supported Platforms

| Platform | Terminals |
| --- | --- |
| Windows | `conhost`, Windows Terminal |
| Linux | Legacy terminals and terminals with Kitty Keyboard Protocol (KKP) support |

## Requirements

* A C++11 compiler
* CMake 3.16 or newer

### Optional Linux dependencies

CMake detects these automatically. The library is configured without the related support when they are missing.

| Dependency | Used for |
| --- | --- |
| PipeWire (`libpipewire-0.3`, `libspa-0.2`) and `pkg-config` | Audio |
| X11 and XInput2 (`Xi`) | X11 input features such as mouse capture |

On Debian or Ubuntu:

```bash
sudo apt install pkg-config libpipewire-0.3-dev libspa-0.2-dev libx11-dev libxi-dev
```

## Installation

1. Download the archive from **Releases**. It contains a single `termokit/` folder.
2. Place it in your project, for example in `libs/termokit/`.
3. Add it to your `CMakeLists.txt`:

```cmake
add_subdirectory(libs/termokit)
target_link_libraries(your_target PRIVATE termokit)
```

*Optional:* to disable a module, remove its `.cpp` and `.h` files from `termokit/` and its subfolders.

## Quick Start

```cpp
#include "termokit.h"
#include <chrono>
#include <thread>

int main() {
    tok::ConsoleBackend backend;
    backend.init();
    backend.clearScreen();
    backend.printStr("Hello, TermOKit! Press Esc to quit.", 0, 0);
    backend.runPollingThread();

    while (true) {
        backend.updateInput();
        if (backend.isKeyJustPressed(tok::KeyboardKey::Escape)) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }

    backend.shutdown(); // also stops the polling thread
    return 0;
}
```

## Documentation

See [DOCUMENTATION.md](DOCUMENTATION.md) for the full API reference, public types and utility functions.

## Known Limitations

* Steam Controller is not supported yet because there is no physical controller to test with.
* Mouse capture is not guaranteed on Linux: focus restore is untested on X11, and Wayland is not targeted.
* On Windows, mouse capture leaves the cursor visible at `(0, 0)` and does not restore its previous position.

## Contributing

Bug reports in **Issues** and **Pull Requests** are welcome, especially with tests on real hardware.

## License

TermOKit is distributed under the [MIT License](LICENSE).
