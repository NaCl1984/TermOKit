# TermOKit

TermOKit is a C++ terminal backend library (`namespace termokit`, alias `namespace tok`) providing terminal control, rendering, input handling, and audio playback via one facade class.

> **Note:** Steam Controller is currently not supported due to the lack of a physical controller for testing. Bug reports in **Issues** and **Pull Requests** with tests on real hardware are welcome.

## Supported Platforms

* **Windows:** `conhost` and Windows Terminal (WT)

* **Linux:** Legacy terminals and terminals with Kitty Keyboard Protocol (KKP) support

## Features

* **Terminal control:** Initialization, screen clearing, cursor management, terminal resizing, and 16-color RGB palette support.

* **Rendering:** Printing plain strings and 16-color strings.

* **Input:** Keyboard, mouse, and gamepad support with state queries and callbacks.

* **Audio:** Raw PCM audio playback.

* **Utilities:** ANSI color escape helpers and audio format conversion tools.

## Installation

1. Download the archive from **Releases**. It contains a single `termokit/` folder with the library source files.

2. Place `termokit/` in your project directory (or a subdirectory like `libs/termokit/`).

3. *(Optional)* To disable specific modules, remove their corresponding `.cpp` and `.h` files from `termokit/` and its subfolders.

### CMake Integration

```cmake
add_subdirectory(termokit) # or libs/termokit
target_link_libraries(your_target PRIVATE termokit)
```

## Quick Start

```cpp
#include "termokit.h"

int main() {
    tok::ConsoleBackend backend;
    backend.init();

    backend.clearScreen();
    backend.printStr("Hello, TermOKit!", 0, 0);

    backend.runPollingThread();
    // Main loop: call backend.updateInput() to process input and callbacks
    backend.stopPollingThread();

    backend.shutdown();
    return 0;
}
```

## Documentation

For the full API reference, public types, and utility functions, see [DOCUMENTATION.md](DOCUMENTATION.md).