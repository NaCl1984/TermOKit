#include "InputManager.h"
#include "input/keyCodeUtil.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <utility>
#include <iostream>

#if TOK_HAS_GAMEPAD
    #ifdef _WIN32
        #include <setupapi.h>
        #include <Xinput.h>
        extern "C" {
            #include <hidsdi.h>
        }
        #pragma comment(lib, "Xinput.lib")
        #pragma comment(lib, "setupapi.lib")
        #pragma comment(lib, "hid.lib")
    #elif defined(__linux__)
        #include <dirent.h>
        #include <cerrno>
        #include <fcntl.h>
        #include <linux/input.h>
        #include <sys/ioctl.h>
        #include <unistd.h>
    #endif
#endif

#if (TOK_HAS_KEYBOARD || TOK_HAS_MOUSE) && defined(__linux__)
    #include <poll.h>
    #include <unistd.h>
#endif

namespace termokit {

namespace {

#if TOK_HAS_GAMEPAD
inline float clampFloat(float v, float lo, float hi) noexcept {
    return (std::max)(lo, (std::min)(v, hi));
}

    #ifdef _WIN32
inline float normalizeUnsignedStick(uint8_t val) noexcept {
    if (val < 128U) {
        return clampFloat((static_cast<float>(val) - 128.0f) / 128.0f, -1.0f, 1.0f);
    }
    return clampFloat((static_cast<float>(val) - 128.0f) / 127.0f, -1.0f, 1.0f);
}
    #elif defined(__linux__)
inline bool testBit(const uint8_t* bits, size_t bit) noexcept {
    return (bits[bit / 8U] & static_cast<uint8_t>(1U << (bit % 8U))) != 0U;
}

inline float normalizeAxisSigned(int32_t val, int32_t minVal, int32_t maxVal, bool invertY = false) noexcept {
    if (maxVal <= minVal) return 0.0f;
    const float mid = 0.5f * (static_cast<float>(minVal) + static_cast<float>(maxVal));
    const float half = 0.5f * static_cast<float>(maxVal - minVal);
    if (half <= 0.0f) return 0.0f;
    float norm = (static_cast<float>(val) - mid) / half;
    if (invertY) norm = -norm;
    return clampFloat(norm, -1.0f, 1.0f);
}

inline float normalizeAxisUnsigned(int32_t val, int32_t minVal, int32_t maxVal) noexcept {
    if (maxVal <= minVal) return 0.0f;
    const float span = static_cast<float>(maxVal - minVal);
    return clampFloat((static_cast<float>(val) - static_cast<float>(minVal)) / span, 0.0f, 1.0f);
}
    #endif
#endif

#if defined(_WIN32) && TOK_HAS_MOUSE
    std::atomic<bool> g_mouseHookBlockClicks{false};
    std::atomic<HWND> g_consoleHwnd{nullptr};
    std::atomic<uint32_t> g_hookMouseBtns{0};

    LRESULT CALLBACK LowLevelMouseHookProc(int nCode, WPARAM wParam, LPARAM lParam) {
        if (nCode == HC_ACTION && g_mouseHookBlockClicks.load(std::memory_order_relaxed)) {
            switch (wParam) {
                case WM_LBUTTONDOWN: g_hookMouseBtns.fetch_or(FROM_LEFT_1ST_BUTTON_PRESSED, std::memory_order_release);  return 1;
                case WM_LBUTTONUP:   g_hookMouseBtns.fetch_and(~FROM_LEFT_1ST_BUTTON_PRESSED, std::memory_order_release); return 1;
                case WM_MBUTTONDOWN: g_hookMouseBtns.fetch_or(FROM_LEFT_2ND_BUTTON_PRESSED, std::memory_order_release);  return 1;
                case WM_MBUTTONUP:   g_hookMouseBtns.fetch_and(~FROM_LEFT_2ND_BUTTON_PRESSED, std::memory_order_release); return 1;
                case WM_RBUTTONDOWN: g_hookMouseBtns.fetch_or(RIGHTMOST_BUTTON_PRESSED, std::memory_order_release);       return 1;
                case WM_RBUTTONUP:   g_hookMouseBtns.fetch_and(~RIGHTMOST_BUTTON_PRESSED, std::memory_order_release);      return 1;
                case WM_XBUTTONDOWN:
                case WM_XBUTTONUP:
                    return 1;
                default:
                    break;
            }
        }
        return CallNextHookEx(nullptr, nCode, wParam, lParam);
    }
#endif

} // namespace

#if TOK_HAS_GAMEPAD && defined(_WIN32)

void InputManager::closeSavedHidDevice() {
    if (m_savedHEvent != nullptr && m_savedHEvent != INVALID_HANDLE_VALUE) {
        CloseHandle(m_savedHEvent);
        m_savedHEvent = nullptr;
    }

    if (m_savedHDevice != nullptr && m_savedHDevice != INVALID_HANDLE_VALUE) {
        CancelIoEx(m_savedHDevice, &m_savedOverlapped);
        CloseHandle(m_savedHDevice);
        m_savedHDevice = INVALID_HANDLE_VALUE;
    }

    m_savedDevPath.clear();
    ZeroMemory(&m_savedOverlapped, sizeof(OVERLAPPED));
    m_savedReport.clear();
    m_currentGamepad = GamepadModel::None;
    m_prevGamepadVibrationM = {-1.0f, -1.0f};
}

uint32_t InputManager::crc32DualsenseBt(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;

    crc ^= 0xA2u;
    for (int k = 0; k < 8; ++k) {
        crc = (crc >> 1) ^ ((crc & 1u) ? 0xEDB88320u : 0u);
    }

    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int k = 0; k < 8; ++k) {
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xEDB88320u : 0u);
        }
    }
    return ~crc;
}

#endif

#ifdef _WIN32
    #if TOK_HAS_MOUSE

LRESULT CALLBACK InputManager::RawMouseWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
if (msg == WM_INPUT) {
    auto* self = reinterpret_cast<InputManager*>(GetWindowLongPtrW(hWnd, GWLP_USERDATA));
    if (self) {
        self->onRawMouseInput(reinterpret_cast<HRAWINPUT>(lParam));
    }
    return 0;
}
return DefWindowProcW(hWnd, msg, wParam, lParam);
}

void InputManager::onRawMouseInput(HRAWINPUT hRawInput) {
    UINT size = 0;
    if (GetRawInputData(hRawInput, RID_INPUT, nullptr, &size, sizeof(RAWINPUTHEADER)) != 0 || size == 0) {
        return;
    }

    alignas(RAWINPUT) BYTE stackBuf[sizeof(RAWINPUT) + 64];
    BYTE* buf = (size <= sizeof(stackBuf)) ? stackBuf : new BYTE[size];

    if (GetRawInputData(hRawInput, RID_INPUT, buf, &size, sizeof(RAWINPUTHEADER)) == size) {
        const auto* raw = reinterpret_cast<const RAWINPUT*>(buf);
        if (raw->header.dwType == RIM_TYPEMOUSE) {
            const RAWMOUSE& m = raw->data.mouse;
            if ((m.usFlags & MOUSE_MOVE_ABSOLUTE) == 0) {
                mouseDeltaX.fetch_add(m.lLastX, std::memory_order_relaxed);
                mouseDeltaY.fetch_add(m.lLastY, std::memory_order_relaxed);
            }
        }
    }

    if (buf != stackBuf) {
        delete[] buf;
    }
}

bool InputManager::createRawMouseWindow() {
    if (rawMouseHwnd_) return true;

    HINSTANCE hInstance = GetModuleHandleW(nullptr);
    const wchar_t* kClassName = L"TermOKitRawInputMsgOnly";

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = &InputManager::RawMouseWndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = kClassName;

    rawMouseClass_ = RegisterClassExW(&wc);
    if (!rawMouseClass_ && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    rawMouseHwnd_ = CreateWindowExW(
        0, kClassName, L"", 0, 0, 0, 0, 0,
        HWND_MESSAGE, nullptr, hInstance, nullptr
    );
    if (!rawMouseHwnd_) {
        destroyRawMouseWindow();
        return false;
    }

    SetWindowLongPtrW(rawMouseHwnd_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    return true;
}

void InputManager::destroyRawMouseWindow() {
    stopMouseCapture();
    uninstallMouseHook();

    if (rawMouseHwnd_) {
        SetWindowLongPtrW(rawMouseHwnd_, GWLP_USERDATA, 0);
        DestroyWindow(rawMouseHwnd_);
        rawMouseHwnd_ = nullptr;
    }
    if (rawMouseClass_) {
        UnregisterClassW(reinterpret_cast<LPCWSTR>(rawMouseClass_), GetModuleHandleW(nullptr));
        rawMouseClass_ = 0;
    }
}

bool InputManager::startMouseCapture(bool confineToTopLeftPixel) {
    if (!createRawMouseWindow()) return false;

    if (!rawMouseRegistered_) {
        RAWINPUTDEVICE rid{};
        rid.usUsagePage = 0x01;
        rid.usUsage = 0x02;
        rid.dwFlags = RIDEV_INPUTSINK | RIDEV_NOLEGACY;
        rid.hwndTarget = rawMouseHwnd_;

        if (!RegisterRawInputDevices(&rid, 1, sizeof(rid))) return false;
        rawMouseRegistered_ = true;
    }

    if (confineToTopLeftPixel && !mouseClipped_) {
        hadPrevClipRect_ = (GetClipCursor(&prevClipRect_) != FALSE);

        POINT pt{};
        GetCursorPos(&pt);
        HMONITOR mon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        RECT target{0, 0, 1, 1};
        if (GetMonitorInfoW(mon, &mi)) {
            target = {mi.rcWork.left, mi.rcWork.top, mi.rcWork.left + 1, mi.rcWork.top + 1};
        }

        mouseClipped_ = (ClipCursor(&target) != FALSE);
        installMouseHook();
    }

    return true;
}

void InputManager::stopMouseCapture() {
    if (mouseClipped_) {
        ClipCursor(hadPrevClipRect_ ? &prevClipRect_ : nullptr);
        mouseClipped_ = false;
        hadPrevClipRect_ = false;
    }

    if (rawMouseRegistered_ && rawMouseHwnd_) {
        RAWINPUTDEVICE rid{};
        rid.usUsagePage = 0x01;
        rid.usUsage = 0x02;
        rid.dwFlags = RIDEV_REMOVE;
        rid.hwndTarget = nullptr;
        RegisterRawInputDevices(&rid, 1, sizeof(rid));
        rawMouseRegistered_ = false;
    }

    uninstallMouseHook();
}

void InputManager::installMouseHook() {
    if (mouseHook_) return;
    g_mouseHookBlockClicks.store(true, std::memory_order_release);
    mouseHook_ = SetWindowsHookExW(
        WH_MOUSE_LL,
        &LowLevelMouseHookProc,
        GetModuleHandleW(nullptr),
        0
    );
}

void InputManager::uninstallMouseHook() {
    g_hookMouseBtns.store(0, std::memory_order_release);
    g_mouseHookBlockClicks.store(false, std::memory_order_release);
    if (mouseHook_) {
        UnhookWindowsHookEx(mouseHook_);
        mouseHook_ = nullptr;
    }
}

    #endif
#endif

#if defined(__linux__) && TOK_HAS_X11
    #if TOK_HAS_MOUSE

bool InputManager::startX11MouseCapture() {
    if (x11PointerGrabbed_ && x11RawSubscribed_) return true;

    XInitThreads();

    if (!x11Display_) {
        x11Display_ = XOpenDisplay(nullptr);
        if (!x11Display_) return false;
        x11Root_ = DefaultRootWindow(x11Display_);
    }

    if (!x11BlankCursor_) {
        char data[1] = {0};
        Pixmap blank = XCreateBitmapFromData(x11Display_, x11Root_, data, 1, 1);
        if (blank != 0) {
            XColor dummy{};
            x11BlankCursor_ = XCreatePixmapCursor(
                x11Display_, blank, blank, &dummy, &dummy, 0, 0
            );
            XFreePixmap(x11Display_, blank);
        }
    }

    if (!x11PointerGrabbed_) {
        const unsigned int mask = ButtonPressMask | ButtonReleaseMask;
        const int grabRes = XGrabPointer(
            x11Display_,
            x11Root_,
            0,
            mask,
            GrabModeAsync,
            GrabModeAsync,
            x11Root_,
            x11BlankCursor_ ? x11BlankCursor_ : 0L,
            CurrentTime
        );
        if (grabRes != GrabSuccess) {
            return false;
        }
        XFlush(x11Display_);
        x11PointerGrabbed_ = true;
    }

    if (!x11RawDisplay_) {
        x11RawDisplay_ = XOpenDisplay(nullptr);
        if (!x11RawDisplay_) {
            stopX11MouseCapture();
            return false;
        }
        x11RawRoot_ = DefaultRootWindow(x11RawDisplay_);
    }

    if (!x11RawXiInitialized_) {
        int event = 0;
        int error = 0;
        if (!XQueryExtension(
                x11RawDisplay_,
                "XInputExtension",
                &x11RawXiOpcode_,
                &event,
                &error)) {
            stopX11MouseCapture();
            return false;
        }

        int major = 2;
        int minor = 0;
        if (XIQueryVersion(x11RawDisplay_, &major, &minor) != Success || major < 2) {
            stopX11MouseCapture();
            return false;
        }
        x11RawXiInitialized_ = true;
    }

    if (!x11RawSubscribed_) {
        unsigned char rawMask[XIMaskLen(XI_RawMotion)] = {};
        XISetMask(rawMask, XI_RawMotion);

        XIEventMask eventMask{};
        eventMask.deviceid = XIAllDevices;
        eventMask.mask_len = sizeof(rawMask);
        eventMask.mask = rawMask;

        x11AllowedSourceIds_.clear();
        int deviceCount = 0;
        if (XIDeviceInfo* devices = XIQueryDevice(x11RawDisplay_, XIAllDevices, &deviceCount)) {
            for (int i = 0; i < deviceCount; ++i) {
                const XIDeviceInfo& dev = devices[i];
                if (dev.use != XISlavePointer || !dev.enabled) continue;

                bool hasAbs = false;
                int relAxes = 0;
                int buttons = 0;
                for (int c = 0; c < dev.num_classes; ++c) {
                    if (dev.classes[c]->type == XIValuatorClass) {
                        auto* val = reinterpret_cast<XIValuatorClassInfo*>(dev.classes[c]);
                        if (val->mode == XIModeAbsolute) hasAbs = true;
                        else if (val->mode == XIModeRelative) ++relAxes;
                    } else if (dev.classes[c]->type == XIButtonClass) {
                        auto* btn = reinterpret_cast<XIButtonClassInfo*>(dev.classes[c]);
                        buttons = std::max(buttons, static_cast<int>(btn->num_buttons));
                    }
                }
                if (!hasAbs && relAxes >= 2 && buttons >= 3) {
                    if (std::find(
                            x11AllowedSourceIds_.begin(),
                            x11AllowedSourceIds_.end(),
                            dev.deviceid
                        ) == x11AllowedSourceIds_.end()) {
                        x11AllowedSourceIds_.push_back(dev.deviceid);
                    }
                }
            }
            XIFreeDeviceInfo(devices);
        }

        if (XISelectEvents(x11RawDisplay_, x11RawRoot_, &eventMask, 1) != Success) {
            stopX11MouseCapture();
            return false;
        }
        XFlush(x11RawDisplay_);
        x11RawSubscribed_ = true;
    }

    return true;
}

void InputManager::stopX11MouseCapture() {
    if (x11RawDisplay_) {
        if (x11RawSubscribed_ && x11RawXiInitialized_) {
            unsigned char emptyMask[XIMaskLen(XI_RawMotion)] = {};
            XIEventMask eventMask{};
            eventMask.deviceid = XIAllDevices;
            eventMask.mask_len = sizeof(emptyMask);
            eventMask.mask = emptyMask;
            XISelectEvents(x11RawDisplay_, x11RawRoot_, &eventMask, 1);
            x11RawSubscribed_ = false;
        }
        XFlush(x11RawDisplay_);
        XCloseDisplay(x11RawDisplay_);
        x11RawDisplay_ = nullptr;
    }
    x11RawRoot_ = 0;
    x11RawXiOpcode_ = 0;
    x11RawXiInitialized_ = false;
    x11AllowedSourceIds_.clear();

    if (!x11Display_) return;

    if (x11PointerGrabbed_) {
        XUngrabPointer(x11Display_, CurrentTime);
        x11PointerGrabbed_ = false;
    }

    if (x11BlankCursor_) {
        XFreeCursor(x11Display_, x11BlankCursor_);
        x11BlankCursor_ = 0;
    }

    XFlush(x11Display_);
    XCloseDisplay(x11Display_);
    x11Display_ = nullptr;
    x11Root_ = 0;
}

void InputManager::pollX11MouseCapture() {
    if (!x11PointerGrabbed_ || !x11Display_) return;

    if (x11RawDisplay_ && x11RawSubscribed_) {
        while (XPending(x11RawDisplay_) > 0) {
            XEvent ev{};
            XNextEvent(x11RawDisplay_, &ev);

            if (ev.type == GenericEvent && ev.xcookie.extension == x11RawXiOpcode_) {
                if (!XGetEventData(x11RawDisplay_, &ev.xcookie)) {
                    continue;
                }

                if (ev.xcookie.evtype == XI_RawMotion && ev.xcookie.data != nullptr) {
                    auto* raw = static_cast<XIRawEvent*>(ev.xcookie.data);

                    const bool allowed = std::find(
                        x11AllowedSourceIds_.begin(),
                        x11AllowedSourceIds_.end(),
                        raw->sourceid
                    ) != x11AllowedSourceIds_.end();
                    if (!allowed) {
                        XFreeEventData(x11RawDisplay_, &ev.xcookie);
                        continue;
                    }

                    double dx = 0.0;
                    double dy = 0.0;
                    int valueIndex = 0;

                    if (raw->raw_values != nullptr) {
                        for (int i = 0; i < raw->valuators.mask_len * 8; ++i) {
                            if (!XIMaskIsSet(raw->valuators.mask, i)) {
                                continue;
                            }
                            const double value = raw->raw_values[valueIndex++];
                            if (i == 0) dx = value;
                            else if (i == 1) dy = value;
                        }
                    }

                    const int64_t deltaX = static_cast<int64_t>(std::llround(dx));
                    const int64_t deltaY = static_cast<int64_t>(std::llround(dy));

                    if (deltaX != 0) {
                        mouseDeltaX.fetch_add(deltaX, std::memory_order_relaxed);
                    }
                    if (deltaY != 0) {
                        mouseDeltaY.fetch_add(deltaY, std::memory_order_relaxed);
                    }
                }

                XFreeEventData(x11RawDisplay_, &ev.xcookie);
            }
        }
    }

    while (XPending(x11Display_) > 0) {
        XEvent ev{};
        XNextEvent(x11Display_, &ev);

        if (ev.type == ButtonPress || ev.type == ButtonRelease) {
            const bool isDown = (ev.type == ButtonPress);

            if (ev.xbutton.button == Button4 || ev.xbutton.button == Button5) {
                if (isDown) {
                    const int16_t delta = (ev.xbutton.button == Button4) ? 1 : -1;
                    m_transferBuffer.push_back(
                        static_cast<KeyEvent>(MouseEvent{
                            2U,
                            static_cast<uint16_t>(MouseKey::Count),
                            false,
                            delta
                        })
                    );
                }
            } else {
                MouseKey mk = MouseKey::Count;
                uint32_t bit = 0;

                if (ev.xbutton.button == Button1) {
                    mk = MouseKey::Left;
                    bit = 1U << 0;
                } else if (ev.xbutton.button == Button2) {
                    mk = MouseKey::Middle;
                    bit = 1U << 1;
                } else if (ev.xbutton.button == Button3) {
                    mk = MouseKey::Right;
                    bit = 1U << 2;
                }

                if (mk != MouseKey::Count) {
                    const uint32_t nextMask = isDown
                        ? (prevMouseBtnsState | bit)
                        : (prevMouseBtnsState & ~bit);

                    if (nextMask != prevMouseBtnsState) {
                        m_transferBuffer.push_back(
                            static_cast<KeyEvent>(MouseEvent{
                                2U,
                                static_cast<uint16_t>(mk),
                                isDown,
                                0
                            })
                        );
                        prevMouseBtnsState = nextMask;
                    }
                }
            }
        }
    }
}

    #endif
#endif

void InputManager::pullingCycle() {
    while (pullRunning.load(std::memory_order_relaxed)) {
        pullInput();
        const std::vector<KeyEvent>& states = m_transferBuffer;
        size_t count = 0;

        const size_t t = tail.load(std::memory_order_relaxed);
        size_t h = head.load(std::memory_order_acquire);

        while (((h + 1U) & PULLING_MASK) != t && count < states.size()) {
            buffer[h] = states[count];
            ++count;
            h = (h + 1U) & PULLING_MASK;
        }

        head.store(h, std::memory_order_release);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
    }

    #if TOK_HAS_MOUSE
    if(m_isCaptured.load(std::memory_order_relaxed)) {
        #if defined(_WIN32)
            destroyRawMouseWindow();
        #endif
        #if defined(__linux__) && TOK_HAS_X11 
            stopX11MouseCapture();
        #endif
    }
    #endif
}

void InputManager::pullInput() {
    m_transferBuffer.clear();

#ifdef _WIN32
    #if TOK_HAS_KEYBOARD || TOK_HAS_MOUSE
    DWORD available = 0;
    if (m_term.hConsoleIn != nullptr && m_term.hConsoleIn != INVALID_HANDLE_VALUE &&
        GetNumberOfConsoleInputEvents(m_term.hConsoleIn, &available) && available > 0) {
            INPUT_RECORD records[64];
            DWORD readCount = 0;
            if (ReadConsoleInput(m_term.hConsoleIn, records, 64, &readCount)) {
                for (DWORD i = 0; i < readCount; ++i) {
                    const INPUT_RECORD& rec = records[i];
        #if TOK_HAS_KEYBOARD
                    if (rec.EventType == KEY_EVENT) {
                        const KEY_EVENT_RECORD& c = rec.Event.KeyEvent;
                        const uint16_t keyCode = static_cast<uint16_t>(ctk(c.wVirtualKeyCode));
                        const bool keyState = (c.bKeyDown != FALSE);

                        if (m_prevKbdStates.get(keyCode) != keyState) {
                            m_transferBuffer.push_back(KeyEvent{1U, keyCode, keyState});
                        }
                        m_prevKbdStates.set(keyCode, keyState);
                    }
        #endif
        #if TOK_HAS_MOUSE
                            
                    // mouse clicks coordinates and scroll delta
                    if (rec.EventType == MOUSE_EVENT) {
                        const MOUSE_EVENT_RECORD& m = rec.Event.MouseEvent;

                        if ((m.dwEventFlags & MOUSE_WHEELED) != 0) {
                            const int16_t scrollDelta = static_cast<int16_t>(HIWORD(m.dwButtonState)) / 120;
                            m_transferBuffer.push_back(static_cast<KeyEvent>(MouseEvent{
                                2U, static_cast<uint16_t>(MouseKey::Count), false, scrollDelta
                            }));
                        }

                        if ((m.dwEventFlags & MOUSE_MOVED) != 0) {
                            mouseX = static_cast<uint16_t>(m.dwMousePosition.X);
                            mouseY = static_cast<uint16_t>(m.dwMousePosition.Y);
                        }

                        const DWORD buttons = LOWORD(m.dwButtonState);

                        if ((buttons & FROM_LEFT_1ST_BUTTON_PRESSED) != (prevMouseBtnsState & FROM_LEFT_1ST_BUTTON_PRESSED)) {
                            m_transferBuffer.push_back(static_cast<KeyEvent>(MouseEvent{
                                2U, static_cast<uint16_t>(MouseKey::Left), (buttons & FROM_LEFT_1ST_BUTTON_PRESSED) != 0, 0
                            }));
                        }
                        if ((buttons & FROM_LEFT_2ND_BUTTON_PRESSED) != (prevMouseBtnsState & FROM_LEFT_2ND_BUTTON_PRESSED)) {
                            m_transferBuffer.push_back(static_cast<KeyEvent>(MouseEvent{
                                2U, static_cast<uint16_t>(MouseKey::Middle), (buttons & FROM_LEFT_2ND_BUTTON_PRESSED) != 0, 0
                            }));
                        }
                        if ((buttons & RIGHTMOST_BUTTON_PRESSED) != (prevMouseBtnsState & RIGHTMOST_BUTTON_PRESSED)) {
                            m_transferBuffer.push_back(static_cast<KeyEvent>(MouseEvent{
                                2U, static_cast<uint16_t>(MouseKey::Right), (buttons & RIGHTMOST_BUTTON_PRESSED) != 0, 0
                            }));
                        }

                        prevMouseBtnsState = buttons;
                }
        #endif
            }
        }
    }

        #if TOK_HAS_MOUSE
    // mouse capture logic
    if(m_needCapture.load(std::memory_order_relaxed) && m_isFirstCaptureOn.load(std::memory_order_relaxed)) { // first activation with window creating
        if(createRawMouseWindow()) m_isFirstCaptureOn.store(false, std::memory_order_relaxed);
    }
    if(m_needCapture.load(std::memory_order_relaxed) && !m_isCaptured.load(std::memory_order_relaxed)){       // mouse capture turn on
        if (TerminalHandler::IsConsoleInFocus() && startMouseCapture(true)) {
            m_isCaptured.store(true, std::memory_order_relaxed);
        }
    }
    if(!m_needCapture.load(std::memory_order_relaxed) && m_isCaptured.load(std::memory_order_relaxed)){       // mouse capture turn off
        stopMouseCapture();
        m_isCaptured.store(false, std::memory_order_relaxed);       
    }
    if(m_isCaptured.load(std::memory_order_relaxed)){                         // mouse capture process
        if (!TerminalHandler::IsConsoleInFocus()) {
            stopMouseCapture();
            m_isCaptured.store(false, std::memory_order_relaxed);
            uninstallMouseHook();
        } else {
            MSG msg{};
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                DispatchMessageW(&msg);
            }
            const uint32_t buttons = g_hookMouseBtns.load(std::memory_order_acquire);
            if ((buttons & FROM_LEFT_1ST_BUTTON_PRESSED) != (prevMouseBtnsState & FROM_LEFT_1ST_BUTTON_PRESSED)) {
                m_transferBuffer.push_back(static_cast<KeyEvent>(MouseEvent{
                    2U, static_cast<uint16_t>(MouseKey::Left), (buttons & FROM_LEFT_1ST_BUTTON_PRESSED) != 0, 0
                }));
            }
            if ((buttons & FROM_LEFT_2ND_BUTTON_PRESSED) != (prevMouseBtnsState & FROM_LEFT_2ND_BUTTON_PRESSED)) {
                m_transferBuffer.push_back(static_cast<KeyEvent>(MouseEvent{
                    2U, static_cast<uint16_t>(MouseKey::Middle), (buttons & FROM_LEFT_2ND_BUTTON_PRESSED) != 0, 0
                }));
            }
            if ((buttons & RIGHTMOST_BUTTON_PRESSED) != (prevMouseBtnsState & RIGHTMOST_BUTTON_PRESSED)) {
                m_transferBuffer.push_back(static_cast<KeyEvent>(MouseEvent{
                    2U, static_cast<uint16_t>(MouseKey::Right), (buttons & RIGHTMOST_BUTTON_PRESSED) != 0, 0
                }));
            }
            prevMouseBtnsState = buttons;
        }
    }
        #endif

    #endif

    #if TOK_HAS_GAMEPAD
    bool isGamepadFinded = false;

    GUID hidGuid{};
    HidD_GetHidGuid(&hidGuid);

    HDEVINFO deviceInfoSet = SetupDiGetClassDevsW(&hidGuid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (deviceInfoSet != INVALID_HANDLE_VALUE) {
        SP_DEVICE_INTERFACE_DATA interfaceData{};
        interfaceData.cbSize = sizeof(SP_DEVICE_INTERFACE_DATA);

        for (DWORD i = 0; ; ++i) {
            if (!SetupDiEnumDeviceInterfaces(deviceInfoSet, nullptr, &hidGuid, i, &interfaceData)) {
                if (GetLastError() == ERROR_NO_MORE_ITEMS) break;
                continue;
            }

            DWORD requiredSize = 0;
            SetupDiGetDeviceInterfaceDetailW(deviceInfoSet, &interfaceData, nullptr, 0, &requiredSize, nullptr);
            if (requiredSize == 0) continue;

            std::vector<uint8_t> detailBuffer(requiredSize);
            auto* detailData = reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(detailBuffer.data());
            detailData->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);

            if (!SetupDiGetDeviceInterfaceDetailW(deviceInfoSet, &interfaceData, detailData, requiredSize, nullptr, nullptr)) {
                continue;
            }

            OVERLAPPED overlapped{};
            HANDLE hEvent = nullptr;
            HANDLE hDevice = INVALID_HANDLE_VALUE;
            HIDP_CAPS caps{};
            PHIDP_PREPARSED_DATA preparasedData = nullptr;
            std::vector<uint8_t> report;
            bool isNewDevice = false;

            auto cleanupUnowned = [&]() {
                if (preparasedData != nullptr) {
                    HidD_FreePreparsedData(preparasedData);
                    preparasedData = nullptr;
                }
                if (isNewDevice) {
                    if (hEvent != nullptr && hEvent != INVALID_HANDLE_VALUE) {
                        CloseHandle(hEvent);
                        hEvent = nullptr;
                    }
                    if (hDevice != INVALID_HANDLE_VALUE) {
                        CloseHandle(hDevice);
                        hDevice = INVALID_HANDLE_VALUE;
                    }
                }
            };

            if (m_savedDevPath != detailData->DevicePath || m_savedDevPath.empty()) {
                if (!m_savedDevPath.empty()) {
                    closeSavedHidDevice();
                }

                isNewDevice = true;

                hDevice = CreateFileW(
                    detailData->DevicePath,
                    GENERIC_READ | GENERIC_WRITE,
                    FILE_SHARE_READ | FILE_SHARE_WRITE,
                    nullptr,
                    OPEN_EXISTING,
                    FILE_FLAG_OVERLAPPED,
                    nullptr
                );
                if (hDevice == INVALID_HANDLE_VALUE) continue;

                hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
                if (hEvent == nullptr) {
                    CloseHandle(hDevice);
                    continue;
                }
                overlapped.hEvent = hEvent;

                HIDD_ATTRIBUTES attrs{};
                attrs.Size = sizeof(attrs);
                if (!HidD_GetAttributes(hDevice, &attrs)) {
                    cleanupUnowned();
                    continue;
                }

                GamepadModel detectedModel = GamepadModel::None;
                if (attrs.VendorID == 0x054c) {
                    switch (attrs.ProductID) {
                        case 0x05C4:
                        case 0x09CC:
                        case 0x0BA0:
                            detectedModel = GamepadModel::Dualshock4;
                            break;
                        case 0x0CE6:
                        case 0x0DF2:
                            detectedModel = GamepadModel::Dualsense;
                            break;
                        default:
                            break;
                    }
                }
                if (detectedModel == GamepadModel::None) {
                    cleanupUnowned();
                    continue;
                }

                if (!HidD_GetPreparsedData(hDevice, &preparasedData)) {
                    cleanupUnowned();
                    continue;
                }

                if (HidP_GetCaps(preparasedData, &caps) != HIDP_STATUS_SUCCESS) {
                    cleanupUnowned();
                    continue;
                }

                if (caps.UsagePage != 0x01 || (caps.Usage != 0x05 && caps.Usage != 0x04)) {
                    cleanupUnowned();
                    continue;
                }

                HidD_FreePreparsedData(preparasedData);
                preparasedData = nullptr;

                report.assign(caps.InputReportByteLength, 0);

                m_currentGamepad = detectedModel;
                m_savedDevPath = detailData->DevicePath;
                m_savedHDevice = hDevice;
                m_savedHEvent = hEvent;
                m_savedOverlapped = overlapped;
                m_savedReport = report;
                isNewDevice = false;

                DWORD bytesReaded = 0;
                if (!ReadFile(hDevice, m_savedReport.data(), static_cast<DWORD>(report.size()), &bytesReaded, &m_savedOverlapped)) {
                    if (GetLastError() != ERROR_IO_PENDING) {
                        closeSavedHidDevice();
                        break;
                    }
                }
            } else {
                hDevice = m_savedHDevice;
                hEvent = m_savedHEvent;
                overlapped = m_savedOverlapped;
            }

            isGamepadFinded = true;

            const DWORD waitStatus = WaitForSingleObject(hEvent, 0);
            if (waitStatus == WAIT_TIMEOUT) {
                cleanupUnowned();
                break;
            }
            if (waitStatus != WAIT_OBJECT_0) {
                closeSavedHidDevice();
                isGamepadFinded = false;
                break;
            }

            DWORD bytesTransferred = 0;
            if (!GetOverlappedResult(hDevice, &m_savedOverlapped, &bytesTransferred, FALSE)) {
                closeSavedHidDevice();
                isGamepadFinded = false;
                break;
            }

            report = m_savedReport;

            switch (m_currentGamepad) {
                case GamepadModel::Dualshock4:
                    parseDs4(report);
                    break;
                case GamepadModel::Dualsense:
                    parseDualsense(report);
                    break;
                case GamepadModel::SteamController:
                    parseSteamCtlr(report);
                    break;
                default:
                    break;
            }

            ResetEvent(hEvent);

            DWORD bytesReaded = 0;
            if (!ReadFile(hDevice, m_savedReport.data(), static_cast<DWORD>(report.size()), &bytesReaded, &m_savedOverlapped)) {
                if (GetLastError() != ERROR_IO_PENDING) {
                    closeSavedHidDevice();
                    isGamepadFinded = false;
                }
            }

            cleanupUnowned();
            break;
        }

        SetupDiDestroyDeviceInfoList(deviceInfoSet);
    }

    if (!isGamepadFinded) {
        XINPUT_STATE xState{};
        for (DWORD slot = 0; slot < XUSER_MAX_COUNT; ++slot) {
            ZeroMemory(&xState, sizeof(xState));
            if (XInputGetState(slot, &xState) != ERROR_SUCCESS) {
                continue;
            }

            isGamepadFinded = true;
            m_currentGamepad = GamepadModel::Xbox;

            const float leftReq  = clampFloat(m_gamepadVibrationM[0].load(std::memory_order_relaxed), 0.0f, 1.0f);
            const float rightReq = clampFloat(m_gamepadVibrationM[1].load(std::memory_order_relaxed), 0.0f, 1.0f);
            const auto now = std::chrono::steady_clock::now();

            if (m_prevGamepadVibrationM[0] != leftReq ||
                m_prevGamepadVibrationM[1] != rightReq ||
                m_gamepadRefreshVibration <= now) {
                XINPUT_VIBRATION vib{};
                vib.wLeftMotorSpeed  = static_cast<WORD>(leftReq * 65535.0f);
                vib.wRightMotorSpeed = static_cast<WORD>(rightReq * 65535.0f);
                XInputSetState(slot, &vib);

                m_prevGamepadVibrationM[0] = leftReq;
                m_prevGamepadVibrationM[1] = rightReq;
                m_gamepadRefreshVibration = now + std::chrono::milliseconds(400);
            }

            if (xState.dwPacketNumber == m_lastXInputPacket[slot]) {
                break;
            }
            m_lastXInputPacket[slot] = xState.dwPacketNumber;

            const auto& pad = xState.Gamepad;
            auto normStick = [](SHORT v) noexcept -> float {
                if (v < 0) return clampFloat(static_cast<float>(v) / 32768.0f, -1.0f, 1.0f);
                return clampFloat(static_cast<float>(v) / 32767.0f, -1.0f, 1.0f);
            };

            m_gamepadSticks[0].x = normStick(pad.sThumbLX);
            m_gamepadSticks[0].y = normStick(pad.sThumbLY);
            m_gamepadSticks[1].x = normStick(pad.sThumbRX);
            m_gamepadSticks[1].y = normStick(pad.sThumbRY);

            m_gamepadTriggers[0] = static_cast<float>(pad.bLeftTrigger) / 255.0f;
            m_gamepadTriggers[1] = static_cast<float>(pad.bRightTrigger) / 255.0f;

            auto syncPadBtn = [&](GamepadKey key, bool pressed) {
                const size_t idx = static_cast<size_t>(key);
                if (m_prevGamepadStates.get(idx) != pressed) {
                    m_prevGamepadStates.set(idx, pressed);
                    m_transferBuffer.push_back(KeyEvent{InputDevice::Gamepad, key, pressed});
                }
            };

            syncPadBtn(GamepadKey::FaceDown,        (pad.wButtons & XINPUT_GAMEPAD_A) != 0);
            syncPadBtn(GamepadKey::FaceRight,       (pad.wButtons & XINPUT_GAMEPAD_B) != 0);
            syncPadBtn(GamepadKey::FaceLeft,        (pad.wButtons & XINPUT_GAMEPAD_X) != 0);
            syncPadBtn(GamepadKey::FaceUp,          (pad.wButtons & XINPUT_GAMEPAD_Y) != 0);
            syncPadBtn(GamepadKey::LeftBumper,      (pad.wButtons & XINPUT_GAMEPAD_LEFT_SHOULDER) != 0);
            syncPadBtn(GamepadKey::RightBumper,     (pad.wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER) != 0);
            syncPadBtn(GamepadKey::MenuBack,        (pad.wButtons & XINPUT_GAMEPAD_BACK) != 0);
            syncPadBtn(GamepadKey::MenuStart,       (pad.wButtons & XINPUT_GAMEPAD_START) != 0);
            syncPadBtn(GamepadKey::LeftStickClick,  (pad.wButtons & XINPUT_GAMEPAD_LEFT_THUMB) != 0);
            syncPadBtn(GamepadKey::RightStickClick, (pad.wButtons & XINPUT_GAMEPAD_RIGHT_THUMB) != 0);
            syncPadBtn(GamepadKey::DpadUp,          (pad.wButtons & XINPUT_GAMEPAD_DPAD_UP) != 0);
            syncPadBtn(GamepadKey::DpadDown,        (pad.wButtons & XINPUT_GAMEPAD_DPAD_DOWN) != 0);
            syncPadBtn(GamepadKey::DpadLeft,        (pad.wButtons & XINPUT_GAMEPAD_DPAD_LEFT) != 0);
            syncPadBtn(GamepadKey::DpadRight,       (pad.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) != 0);

            break;
        }
    }

    if (!isGamepadFinded) {
        m_currentGamepad = GamepadModel::None;
        m_gamepadTriggers = {0.0f, 0.0f};
        m_gamepadSticks = {{StickAxis{0.0f, 0.0f}, StickAxis{0.0f, 0.0f}}};
        m_gamepadVibrationM[0].store(0.0f, std::memory_order_relaxed);
        m_gamepadVibrationM[1].store(0.0f, std::memory_order_relaxed);
        m_prevGamepadVibrationM = {{-1.0f, -1.0f}};
    }
    #endif

#elif defined(__linux__)
    #if TOK_HAS_KEYBOARD || TOK_HAS_MOUSE
    const auto now = std::chrono::steady_clock::now();

        #if TOK_HAS_KEYBOARD
    auto applyKeyState = [&](uint16_t code, bool pressed, bool fromKitty) {
        if (code >= static_cast<uint16_t>(KeyboardKey::Count)) return;
        if (pressed) {
            if (!fromKitty) {
                m_linuxLegacyKeys.set(code, true);
                m_linuxKeyLastSeen[code] = now;
            }
            if (!m_prevKbdStates.get(code)) {
                m_prevKbdStates.set(code, true);
                m_transferBuffer.push_back(KeyEvent{static_cast<uint16_t>(InputDevice::Keyboard), code, true});
            }
        } else {
            m_linuxLegacyKeys.set(code, false);
            if (m_prevKbdStates.get(code)) {
                m_prevKbdStates.set(code, false);
                m_transferBuffer.push_back(KeyEvent{static_cast<uint16_t>(InputDevice::Keyboard), code, false});
            }
        }
    };

    auto pressKey = [&](uint16_t code, bool isLegacy) {
        if (isLegacy) m_linuxLegacyKeys.set(code, true);
        applyKeyState(code, true, !isLegacy);
    };

    auto releaseAll = [&]() {
        for (uint16_t k = 0; k < static_cast<uint16_t>(KeyboardKey::Count); ++k) {
            if (m_prevKbdStates.get(k)) {
                m_linuxLegacyKeys.set(k, false);
                applyKeyState(k, false, false);
            }
        }
    };
        #endif

    struct pollfd pfd { STDIN_FILENO, POLLIN, 0 };
    if (poll(&pfd, 1, 0) > 0) {
        char rawBuf[64];
        const ssize_t n = read(STDIN_FILENO, rawBuf, sizeof(rawBuf));
        if (n > 0) m_linuxSeqBuf.append(rawBuf, static_cast<size_t>(n));
    }

    size_t i = 0;
    while (i < m_linuxSeqBuf.size()) {
        const unsigned char c0 = static_cast<unsigned char>(m_linuxSeqBuf[i]);

        if (c0 != 27) {
        #if TOK_HAS_KEYBOARD
            const KeyboardKey mapped = ctk(SeqView(m_linuxSeqBuf.data() + i, 1));
            if (mapped != KeyboardKey::Count) {
                pressKey(static_cast<uint16_t>(mapped), true);
            }
        #endif
            ++i;
            continue;
        }

        if (i + 1 >= m_linuxSeqBuf.size()) {
            struct pollfd escPoll { STDIN_FILENO, POLLIN, 0 };
            if (poll(&escPoll, 1, 15) > 0) {
                char extra[32];
                const ssize_t en = read(STDIN_FILENO, extra, sizeof(extra));
                if (en > 0) {
                    m_linuxSeqBuf.append(extra, static_cast<size_t>(en));
                    continue;
                }
            }
        #if TOK_HAS_KEYBOARD
            pressKey(static_cast<uint16_t>(KeyboardKey::Escape), true);
        #endif
            ++i;
            continue;
        }

        if (m_linuxSeqBuf[i + 1] == '[' && i + 2 < m_linuxSeqBuf.size() && m_linuxSeqBuf[i + 2] == '<') {
            size_t p = i + 3;
            int btn = 0, x = 0, y = 0, field = 0;
            char endCh = 0;
            bool parsed = false;

            while (p < m_linuxSeqBuf.size()) {
                const char ch = m_linuxSeqBuf[p];
                if (ch >= '0' && ch <= '9') {
                    const int d = ch - '0';
                    if (field == 0) btn = btn * 10 + d;
                    else if (field == 1) x = x * 10 + d;
                    else if (field == 2) y = y * 10 + d;
                } else if (ch == ';') {
                    ++field;
                } else if (ch == 'M' || ch == 'm') {
                    endCh = ch;
                    parsed = (field == 2);
                    ++p;
                    break;
                } else {
                    break;
                }
                ++p;
            }

            if (!parsed) {
                if (p >= m_linuxSeqBuf.size()) break;
                i = p;
                continue;
            }

        #if TOK_HAS_MOUSE
            mouseX = static_cast<uint16_t>(x > 0 ? x - 1 : 0);
            mouseY = static_cast<uint16_t>(y > 0 ? y - 1 : 0);

            const bool isMotion = (btn & 32) != 0;
            const bool isWheel = (btn & 64) != 0;
            const bool isDown = (endCh == 'M');
            const int codeBits = btn & 3;

            if (isWheel) {
                if (codeBits == 0 || codeBits == 1) {
                    const int16_t delta = (codeBits == 0) ? 1 : -1;
                    m_transferBuffer.push_back(static_cast<KeyEvent>(MouseEvent{
                        2U, static_cast<uint16_t>(MouseKey::Count), false, delta
                    }));
                }
            } else if (!isMotion) {
                MouseKey mk = MouseKey::Count;
                if (codeBits == 0)      mk = MouseKey::Left;
                else if (codeBits == 1) mk = MouseKey::Middle;
                else if (codeBits == 2) mk = MouseKey::Right;

                if (mk != MouseKey::Count) {
                    const uint16_t bit = static_cast<uint16_t>(1U << codeBits);
                    const uint16_t nextMask = isDown
                        ? static_cast<uint16_t>(prevMouseBtnsState | bit)
                        : static_cast<uint16_t>(prevMouseBtnsState & ~bit);

                    if (nextMask != prevMouseBtnsState) {
                        m_transferBuffer.push_back(static_cast<KeyEvent>(MouseEvent{
                            2U, static_cast<uint16_t>(mk), isDown, 0
                        }));
                        prevMouseBtnsState = nextMask;
                    }
                }
            }
        #else
            (void)btn;
            (void)endCh;
        #endif

            i = p;
            continue;
        }

        if (m_linuxSeqBuf[i + 1] == '[') {
            size_t p = i + 2;
            while (p < m_linuxSeqBuf.size() &&
                   !((m_linuxSeqBuf[p] >= 'A' && m_linuxSeqBuf[p] <= 'Z') ||
                     (m_linuxSeqBuf[p] >= 'a' && m_linuxSeqBuf[p] <= 'z') ||
                     m_linuxSeqBuf[p] == '~')) {
                ++p;
            }
            if (p >= m_linuxSeqBuf.size()) break;

            const char finalCh = m_linuxSeqBuf[p];
            ++p;

        #if TOK_HAS_KEYBOARD
            if (i + 2 < m_linuxSeqBuf.size() && m_linuxSeqBuf[i + 2] == '?' && finalCh == 'u') {
                m_kittySupported = true;
                i = p;
                continue;
            }

            if (finalCh == 'I') { i = p; continue; }
            if (finalCh == 'O') { releaseAll(); i = p; continue; }

            int p1 = 0, p2 = 1, eventType = 1;
            (void)p2;
            bool hasEventType = false;
            int paramIdx = 0, subIdx = 0, val = 0;
            bool hasVal = false;

            auto commit = [&](int pi, int si, int v, bool has) {
                if (!has) return;
                if (pi == 0 && si == 0) p1 = v;
                else if (pi == 1 && si == 0) p2 = v;
                else if (pi == 1 && si == 1) { eventType = v; hasEventType = true; }
            };

            for (size_t k = i + 2; k < p - 1; ++k) {
                const char ch = m_linuxSeqBuf[k];
                if (ch >= '0' && ch <= '9') { val = val * 10 + (ch - '0'); hasVal = true; }
                else if (ch == ':') { commit(paramIdx, subIdx, val, hasVal); ++subIdx; val = 0; hasVal = false; }
                else if (ch == ';') { commit(paramIdx, subIdx, val, hasVal); ++paramIdx; subIdx = 0; val = 0; hasVal = false; }
            }
            commit(paramIdx, subIdx, val, hasVal);

            uint16_t code = static_cast<uint16_t>(KeyboardKey::Count);
            bool isKittySeq = false;

            if (finalCh == 'u') {
                isKittySeq = true;
                if (p1 >= 57441 && p1 <= 57448) {
                    KeyboardKey mk = KeyboardKey::Count;
                    switch (p1) {
                        case 57441: case 57445: mk = KeyboardKey::Shift; break;
                        case 57442: case 57446: mk = KeyboardKey::Ctrl;  break;
                        case 57443: case 57447: mk = KeyboardKey::Alt;   break;
                        default: break;
                    }
                    if (mk != KeyboardKey::Count) {
                        applyKeyState(static_cast<uint16_t>(mk), eventType != 3, true);
                    }
                    i = p;
                    continue;
                }
                if (p1 == 27) {
                    code = static_cast<uint16_t>(KeyboardKey::Escape);
                } else if (p1 >= 9 && p1 <= 127) {
                    const char b = static_cast<char>(p1);
                    const KeyboardKey m2 = ctk(SeqView(&b, 1));
                    if (m2 != KeyboardKey::Count) code = static_cast<uint16_t>(m2);
                }
            } else if (finalCh == '~') {
                isKittySeq = m_kittySupported || hasEventType || (eventType == 2 || eventType == 3);
                switch (p1) {
                    case 2:  code = static_cast<uint16_t>(KeyboardKey::Insert);   break;
                    case 3:  code = static_cast<uint16_t>(KeyboardKey::Delete);   break;
                    case 5:  code = static_cast<uint16_t>(KeyboardKey::PageUp);   break;
                    case 6:  code = static_cast<uint16_t>(KeyboardKey::PageDown); break;
                    case 15: code = static_cast<uint16_t>(KeyboardKey::F5);       break;
                    case 17: code = static_cast<uint16_t>(KeyboardKey::F6);       break;
                    case 18: code = static_cast<uint16_t>(KeyboardKey::F7);       break;
                    case 19: code = static_cast<uint16_t>(KeyboardKey::F8);       break;
                    case 20: code = static_cast<uint16_t>(KeyboardKey::F9);       break;
                    case 21: code = static_cast<uint16_t>(KeyboardKey::F10);      break;
                    case 23: code = static_cast<uint16_t>(KeyboardKey::F11);      break;
                    case 24: code = static_cast<uint16_t>(KeyboardKey::F12);      break;
                }
            } else {
                isKittySeq = m_kittySupported || hasEventType || (eventType == 2 || eventType == 3);
                char buf[4] = {'\x1b', '[', finalCh, 0};
                KeyboardKey mapped = ctk(SeqView(buf, 3));
                if (mapped == KeyboardKey::Count) {
                    buf[1] = 'O';
                    mapped = ctk(SeqView(buf, 3));
                }
                if (mapped != KeyboardKey::Count) code = static_cast<uint16_t>(mapped);
            }

            if (code != static_cast<uint16_t>(KeyboardKey::Count)) {
                applyKeyState(code, isKittySeq ? (eventType != 3) : true, isKittySeq);
            }
        #else
            (void)finalCh;
        #endif

            i = p;
            continue;
        }

        size_t p = i + 1;
        if (m_linuxSeqBuf[p] == 'O') {
            if (p + 1 >= m_linuxSeqBuf.size()) break;
            p += 2;
        } else {
            ++p;
        }

        #if TOK_HAS_KEYBOARD
        const KeyboardKey mapped = ctk(SeqView(m_linuxSeqBuf.data() + i, p - i));
        if (mapped != KeyboardKey::Count) pressKey(static_cast<uint16_t>(mapped), true);
        #endif
        i = p;
    }

    m_linuxSeqBuf.erase(0, i);

    #if TOK_HAS_MOUSE && TOK_HAS_X11
        const bool needCap = m_needCapture.load(std::memory_order_relaxed);
        const bool isCap = m_isCaptured.load(std::memory_order_relaxed);

        if (needCap && !isCap) {
            if (startX11MouseCapture()) {
                m_isCaptured.store(true, std::memory_order_relaxed);
            }
        } else if (!needCap && isCap) {
            stopX11MouseCapture();
            m_isCaptured.store(false, std::memory_order_relaxed);
        } else if (isCap) {
            pollX11MouseCapture();
        }
    #endif

        #if TOK_HAS_KEYBOARD
    for (uint16_t code = 0; code < static_cast<uint16_t>(KeyboardKey::Count); ++code) {
        if (m_linuxLegacyKeys.get(code) && (now - m_linuxKeyLastSeen[code]) > std::chrono::milliseconds(60)) {
            m_linuxLegacyKeys.set(code, false);
            if (m_prevKbdStates.get(code)) {
                m_prevKbdStates.set(code, false);
                m_transferBuffer.push_back(KeyEvent{static_cast<uint16_t>(InputDevice::Keyboard), code, false});
            }
        }
    }
        #endif
    #endif

    #if TOK_HAS_GAMEPAD
    const auto nowPad = std::chrono::steady_clock::now();

    auto syncBtn = [&](GamepadKey key, bool pressed) {
        if (key >= GamepadKey::Count) return;
        const size_t idx = static_cast<size_t>(key);
        if (m_prevGamepadStates.get(idx) != pressed) {
            m_prevGamepadStates.set(idx, pressed);
            m_transferBuffer.push_back(KeyEvent{InputDevice::Gamepad, key, pressed});
        }
    };

    auto dropGamepad = [&]() {
        if (m_linuxGamepadFd >= 0) {
            if (m_linuxHasRumble && m_linuxRumbleEffectId >= 0) {
                ioctl(m_linuxGamepadFd, EVIOCRMFF, m_linuxRumbleEffectId);
            }
            close(m_linuxGamepadFd);
            m_linuxGamepadFd = -1;
        }
        m_linuxAbsPresent.fill(false);
        m_linuxAbsMin.fill(0);
        m_linuxAbsMax.fill(0);
        m_linuxHasRumble = false;
        m_linuxRumbleEffectId = -1;
        m_prevGamepadVibrationM = {-1.0f, -1.0f};
        m_gamepadTriggers = {0.0f, 0.0f};
        m_gamepadSticks[0] = StickAxis{0.0f, 0.0f};
        m_gamepadSticks[1] = StickAxis{0.0f, 0.0f};

        for (uint16_t k = 0; k < static_cast<uint16_t>(GamepadKey::Count); ++k) {
            if (m_prevGamepadStates.get(k)) {
                m_prevGamepadStates.set(k, false);
                m_transferBuffer.push_back(KeyEvent{static_cast<uint16_t>(InputDevice::Gamepad), k, false});
            }
        }
        m_currentGamepad = GamepadModel::None;
    };

    if (m_linuxGamepadFd < 0) {
        m_currentGamepad = GamepadModel::None;
        if (nowPad >= m_linuxScanCooldown) {
            m_linuxScanCooldown = nowPad + std::chrono::milliseconds(500);
            if (DIR* dir = opendir("/dev/input")) {
                struct dirent* ent = nullptr;
                while ((ent = readdir(dir)) != nullptr) {
                    if (std::strncmp(ent->d_name, "event", 5) != 0) continue;

                    const std::string path = std::string("/dev/input/") + ent->d_name;
                    int flags = O_RDWR | O_NONBLOCK;
                    int fd = open(path.c_str(), flags);
                    if (fd < 0 && (errno == EACCES || errno == EROFS)) {
                        flags = O_RDONLY | O_NONBLOCK;
                        fd = open(path.c_str(), flags);
                    }
                    if (fd < 0) continue;

                    char devName[256]{};
                    if (ioctl(fd, EVIOCGNAME(sizeof(devName)), devName) >= 0) {
                        const SeqView nView(devName, std::strlen(devName));
                        auto contains = [&](const char* sub) -> bool {
                            const size_t subLen = std::strlen(sub);
                            if (subLen == 0 || nView.size < subLen) return false;
                            for (size_t pos = 0; pos + subLen <= nView.size; ++pos) {
                                if (std::memcmp(nView.data + pos, sub, subLen) == 0) return true;
                            }
                            return false;
                        };
                        if (contains("VirtualBox") || contains("Mouse") || contains("Tablet") ||
                            contains("Touchpad") || contains("Motion Sensors")) {
                            close(fd);
                            continue;
                        }
                    }

                    uint8_t evBits[(EV_MAX + 7) / 8]{};
                    uint8_t absBits[(ABS_MAX + 7) / 8]{};
                    uint8_t keyBits[(KEY_MAX + 7) / 8]{};
                    if (ioctl(fd, EVIOCGBIT(0, sizeof(evBits)), evBits) < 0 ||
                        !testBit(evBits, EV_KEY) || !testBit(evBits, EV_ABS) ||
                        ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(absBits)), absBits) < 0 ||
                        ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keyBits)), keyBits) < 0) {
                        close(fd);
                        continue;
                    }

                    const bool hasPadBtn = testBit(keyBits, BTN_SOUTH) || testBit(keyBits, BTN_GAMEPAD) ||
                                         testBit(keyBits, BTN_TL) || testBit(keyBits, BTN_TR) ||
                                         testBit(keyBits, BTN_START) || testBit(keyBits, BTN_SELECT);
                    if (!hasPadBtn) {
                        close(fd);
                        continue;
                    }

                    m_linuxAbsPresent.fill(false);
                    m_linuxAbsMin.fill(0);
                    m_linuxAbsMax.fill(0);
                    for (size_t a = 0; a < m_linuxAbsPresent.size(); ++a) {
                        if (testBit(absBits, a)) {
                            struct input_absinfo info{};
                            if (ioctl(fd, EVIOCGABS(static_cast<unsigned int>(a)), &info) == 0) {
                                m_linuxAbsPresent[a] = true;
                                m_linuxAbsMin[a] = info.minimum;
                                m_linuxAbsMax[a] = info.maximum;
                            }
                        }
                    }

                    m_linuxHasRumble = false;
                    m_linuxRumbleEffectId = -1;
                    if ((flags & O_ACCMODE) == O_RDWR && testBit(evBits, EV_FF)) {
                        uint8_t ffBits[(FF_MAX + 7) / 8]{};
                        if (ioctl(fd, EVIOCGBIT(EV_FF, sizeof(ffBits)), ffBits) >= 0 && testBit(ffBits, FF_RUMBLE)) {
                            struct ff_effect eff{};
                            eff.type = FF_RUMBLE;
                            eff.id = -1;
                            if (ioctl(fd, EVIOCSFF, &eff) >= 0) {
                                m_linuxHasRumble = true;
                                m_linuxRumbleEffectId = eff.id;
                            }
                        }
                    }

                    struct input_id devId{};
                    m_currentGamepad = GamepadModel::Generic;
                    if (ioctl(fd, EVIOCGID, &devId) == 0) {
                        if (devId.vendor == 0x054c) {
                            m_currentGamepad = (devId.product == 0x0ce6 || devId.product == 0x0df2)
                                ? GamepadModel::Dualsense
                                : GamepadModel::Dualshock4;
                        } else if (devId.vendor == 0x045e) {
                            m_currentGamepad = GamepadModel::Xbox;
                        } else if (devId.vendor == 0x28de) {
                            m_currentGamepad = GamepadModel::SteamController;
                        }
                    }

                    m_linuxGamepadFd = fd;
                    break;
                }
                closedir(dir);
            }
        }
    }

    if (m_linuxGamepadFd >= 0) {
        struct input_event ev{};
        while (true) {
            const ssize_t n = read(m_linuxGamepadFd, &ev, sizeof(ev));
            if (n == static_cast<ssize_t>(sizeof(ev))) {
                if (ev.type == EV_KEY && ev.value != 2) {
                    GamepadKey gk = GamepadKey::Count;
                    switch (ev.code) {
                        case BTN_SOUTH:      gk = GamepadKey::FaceDown; break;
                        case BTN_EAST:       gk = GamepadKey::FaceRight; break;
                        case BTN_NORTH:      gk = GamepadKey::FaceUp; break;
                        case BTN_WEST:       gk = GamepadKey::FaceLeft; break;
                        case BTN_TL:         gk = GamepadKey::LeftBumper; break;
                        case BTN_TR:         gk = GamepadKey::RightBumper; break;
                        case BTN_SELECT:     gk = GamepadKey::MenuBack; break;
                        case BTN_START:      gk = GamepadKey::MenuStart; break;
                        case BTN_MODE:       gk = GamepadKey::Guide; break;
                        case BTN_THUMBL:     gk = GamepadKey::LeftStickClick; break;
                        case BTN_THUMBR:     gk = GamepadKey::RightStickClick; break;
                        case BTN_DPAD_UP:    gk = GamepadKey::DpadUp; break;
                        case BTN_DPAD_DOWN:  gk = GamepadKey::DpadDown; break;
                        case BTN_DPAD_LEFT:  gk = GamepadKey::DpadLeft; break;
                        case BTN_DPAD_RIGHT: gk = GamepadKey::DpadRight; break;
                        default: break;
                    }
                    if (gk != GamepadKey::Count) syncBtn(gk, ev.value != 0);
                } else if (ev.type == EV_ABS && ev.code < m_linuxAbsPresent.size() && m_linuxAbsPresent[ev.code]) {
                    const int32_t mn = m_linuxAbsMin[ev.code];
                    const int32_t mx = m_linuxAbsMax[ev.code];
                    switch (ev.code) {
                        case ABS_X:     m_gamepadSticks[0].x = normalizeAxisSigned(ev.value, mn, mx, false); break;
                        case ABS_Y:     m_gamepadSticks[0].y = normalizeAxisSigned(ev.value, mn, mx, true); break;
                        case ABS_RX:    m_gamepadSticks[1].x = normalizeAxisSigned(ev.value, mn, mx, false); break;
                        case ABS_RY:    m_gamepadSticks[1].y = normalizeAxisSigned(ev.value, mn, mx, true); break;
                        case ABS_Z:
                        case ABS_BRAKE: m_gamepadTriggers[0] = normalizeAxisUnsigned(ev.value, mn, mx); break;
                        case ABS_RZ:
                        case ABS_GAS:   m_gamepadTriggers[1] = normalizeAxisUnsigned(ev.value, mn, mx); break;
                        case ABS_HAT0X:
                            syncBtn(GamepadKey::DpadLeft,  ev.value < 0);
                            syncBtn(GamepadKey::DpadRight, ev.value > 0);
                            break;
                        case ABS_HAT0Y:
                            syncBtn(GamepadKey::DpadUp,    ev.value < 0);
                            syncBtn(GamepadKey::DpadDown,  ev.value > 0);
                            break;
                        default: break;
                    }
                }
            } else if (n < 0) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) break;
                if (errno == EINTR) continue;
                dropGamepad();
                break;
            } else {
                break;
            }
        }

        if (m_linuxGamepadFd >= 0 && m_linuxHasRumble && m_linuxRumbleEffectId >= 0) {
            const float leftVal  = clampFloat(m_gamepadVibrationM[0].load(std::memory_order_relaxed), 0.0f, 1.0f);
            const float rightVal = clampFloat(m_gamepadVibrationM[1].load(std::memory_order_relaxed), 0.0f, 1.0f);
            if (m_prevGamepadVibrationM[0] != leftVal ||
                m_prevGamepadVibrationM[1] != rightVal ||
                m_gamepadRefreshVibration <= nowPad) {
                struct ff_effect eff{};
                eff.type = FF_RUMBLE;
                eff.id = m_linuxRumbleEffectId;
                eff.u.rumble.strong_magnitude = static_cast<uint16_t>(leftVal * 65535.0f);
                eff.u.rumble.weak_magnitude   = static_cast<uint16_t>(rightVal * 65535.0f);
                if (ioctl(m_linuxGamepadFd, EVIOCSFF, &eff) >= 0) {
                    struct input_event play{};
                    play.type = EV_FF;
                    play.code = static_cast<uint16_t>(m_linuxRumbleEffectId);
                    play.value = 1;
                    if (write(m_linuxGamepadFd, &play, sizeof(play)) < 0 && errno != EAGAIN) {
                        dropGamepad();
                    } else {
                        m_prevGamepadVibrationM[0] = leftVal;
                        m_prevGamepadVibrationM[1] = rightVal;
                        m_gamepadRefreshVibration = nowPad + std::chrono::milliseconds(400);
                    }
                }
            }
        }
    }
    #endif
#endif
}

#if TOK_HAS_GAMEPAD && defined(_WIN32)

void InputManager::parseDs4(const std::vector<uint8_t>& report) {
    if (m_savedHDevice == nullptr || m_savedHDevice == INVALID_HANDLE_VALUE) return;
    if (report.size() < 10) return;

    const uint8_t byteOffset = (report[0] == 0x11) ? 3U : 0U;
    if (report.size() <= static_cast<size_t>(9 + byteOffset)) return;

    m_gamepadSticks[0].x = normalizeUnsignedStick(report[1 + byteOffset]);
    m_gamepadSticks[0].y = -normalizeUnsignedStick(report[2 + byteOffset]);
    m_gamepadSticks[1].x = normalizeUnsignedStick(report[3 + byteOffset]);
    m_gamepadSticks[1].y = -normalizeUnsignedStick(report[4 + byteOffset]);

    m_gamepadTriggers[0] = static_cast<float>(report[8 + byteOffset]) / 255.0f;
    m_gamepadTriggers[1] = static_cast<float>(report[9 + byteOffset]) / 255.0f;

    const uint8_t hatSwitch = report[5 + byteOffset] & 0x0FU;
    GamepadKey firstKey = GamepadKey::Count;
    GamepadKey secondKey = GamepadKey::Count;

    switch (hatSwitch) {
        case 0: firstKey = GamepadKey::DpadUp; break;
        case 1: firstKey = GamepadKey::DpadUp; secondKey = GamepadKey::DpadRight; break;
        case 2: firstKey = GamepadKey::DpadRight; break;
        case 3: firstKey = GamepadKey::DpadRight; secondKey = GamepadKey::DpadDown; break;
        case 4: firstKey = GamepadKey::DpadDown; break;
        case 5: firstKey = GamepadKey::DpadDown; secondKey = GamepadKey::DpadLeft; break;
        case 6: firstKey = GamepadKey::DpadLeft; break;
        case 7: firstKey = GamepadKey::DpadLeft; secondKey = GamepadKey::DpadUp; break;
        default: break;
    }

    for (uint8_t d = static_cast<uint8_t>(GamepadKey::DpadUp); d <= static_cast<uint8_t>(GamepadKey::DpadRight); ++d) {
        if (static_cast<uint8_t>(firstKey) != d && static_cast<uint8_t>(secondKey) != d && m_prevGamepadStates.get(d)) {
            m_transferBuffer.push_back(KeyEvent{3U, d, false});
            m_prevGamepadStates.set(d, false);
        }
    }
    if (firstKey != GamepadKey::Count) {
        m_transferBuffer.push_back(KeyEvent{3U, static_cast<uint16_t>(firstKey), true});
        m_prevGamepadStates.set(static_cast<size_t>(firstKey), true);
    }
    if (secondKey != GamepadKey::Count) {
        m_transferBuffer.push_back(KeyEvent{3U, static_cast<uint16_t>(secondKey), true});
        m_prevGamepadStates.set(static_cast<size_t>(secondKey), true);
    }

    auto syncBtn = [&](GamepadKey key, bool pressed) {
        const size_t idx = static_cast<size_t>(key);
        if (m_prevGamepadStates.get(idx) != pressed) {
            m_prevGamepadStates.set(key, pressed);
            m_transferBuffer.push_back(KeyEvent{InputDevice::Gamepad, key, pressed});
        }
    };

    const uint8_t faceBtns = static_cast<uint8_t>((report[5 + byteOffset] & 0xF0U) >> 4);
    syncBtn(GamepadKey::FaceLeft,  (faceBtns & 0x01U) != 0);
    syncBtn(GamepadKey::FaceDown,  (faceBtns & 0x02U) != 0);
    syncBtn(GamepadKey::FaceRight, (faceBtns & 0x04U) != 0);
    syncBtn(GamepadKey::FaceUp,    (faceBtns & 0x08U) != 0);

    const uint8_t btns1 = report[6 + byteOffset];
    syncBtn(GamepadKey::LeftBumper,      (btns1 & 0x01U) != 0);
    syncBtn(GamepadKey::RightBumper,     (btns1 & 0x02U) != 0);
    syncBtn(GamepadKey::MenuBack,        (btns1 & 0x10U) != 0);
    syncBtn(GamepadKey::MenuStart,       (btns1 & 0x20U) != 0);
    syncBtn(GamepadKey::LeftStickClick,  (btns1 & 0x40U) != 0);
    syncBtn(GamepadKey::RightStickClick, (btns1 & 0x80U) != 0);

    const uint8_t btns2 = report[7 + byteOffset];
    syncBtn(GamepadKey::Guide, (btns2 & 0x01U) != 0);

    const float leftVal  = clampFloat(m_gamepadVibrationM[0].load(std::memory_order_relaxed), 0.0f, 1.0f);
    const float rightVal = clampFloat(m_gamepadVibrationM[1].load(std::memory_order_relaxed), 0.0f, 1.0f);
    const auto now = std::chrono::steady_clock::now();

    if (m_prevGamepadVibrationM[0] != leftVal ||
        m_prevGamepadVibrationM[1] != rightVal ||
        m_gamepadRefreshVibration <= now) {
        const uint8_t leftByte  = static_cast<uint8_t>(leftVal * 255.0f);
        const uint8_t rightByte = static_cast<uint8_t>(rightVal * 255.0f);
        const bool isBt = (report[0] == 0x11);

        std::vector<uint8_t> outReport;
        if (!isBt) {
            outReport.assign(32, 0);
            outReport[0] = 0x05;
            outReport[1] = 0x01;
            outReport[4] = rightByte;
            outReport[5] = leftByte;
        } else {
            outReport.assign(78, 0);
            outReport[0] = 0x11;
            outReport[1] = 0xC0;
            outReport[3] = 0x01;
            outReport[6] = rightByte;
            outReport[7] = leftByte;
        }

        HANDLE hWriteEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (hWriteEvent != nullptr) {
            OVERLAPPED writeOv{};
            writeOv.hEvent = hWriteEvent;

            DWORD written = 0;
            BOOL ok = WriteFile(
                m_savedHDevice,
                outReport.data(),
                static_cast<DWORD>(outReport.size()),
                &written,
                &writeOv
            );

            if (!ok && GetLastError() == ERROR_IO_PENDING) {
                if (WaitForSingleObject(hWriteEvent, 1) == WAIT_OBJECT_0) {
                    ok = GetOverlappedResult(m_savedHDevice, &writeOv, &written, FALSE);
                } else {
                    CancelIoEx(m_savedHDevice, &writeOv);
                    ok = FALSE;
                }
            }

            CloseHandle(hWriteEvent);

            if (ok) {
                m_prevGamepadVibrationM[0] = leftVal;
                m_prevGamepadVibrationM[1] = rightVal;
                m_gamepadRefreshVibration = now + std::chrono::milliseconds(400);
            }
        }
    }
}

void InputManager::parseDualsense(const std::vector<uint8_t>& report) {
    if (report.empty() || m_savedHDevice == nullptr || m_savedHDevice == INVALID_HANDLE_VALUE) return;

    size_t offset = 0;
    if (report[0] == 0x01 && report.size() >= 11) {
        offset = 1;
    } else if (report[0] == 0x31 && report.size() >= 12) {
        offset = 2;
    } else {
        return;
    }

    m_gamepadSticks[0].x = normalizeUnsignedStick(report[offset + 0]);
    m_gamepadSticks[0].y = -normalizeUnsignedStick(report[offset + 1]);
    m_gamepadSticks[1].x = normalizeUnsignedStick(report[offset + 2]);
    m_gamepadSticks[1].y = -normalizeUnsignedStick(report[offset + 3]);

    m_gamepadTriggers[0] = static_cast<float>(report[offset + 4]) / 255.0f;
    m_gamepadTriggers[1] = static_cast<float>(report[offset + 5]) / 255.0f;

    if (report.size() <= offset + 9) return;

    const uint8_t b0 = report[offset + 7];
    const uint8_t b1 = report[offset + 8];
    const uint8_t b2 = report[offset + 9];

    const uint8_t hatSwitch = b0 & 0x0FU;
    GamepadKey firstKey = GamepadKey::Count;
    GamepadKey secondKey = GamepadKey::Count;

    switch (hatSwitch) {
        case 0: firstKey = GamepadKey::DpadUp; break;
        case 1: firstKey = GamepadKey::DpadUp; secondKey = GamepadKey::DpadRight; break;
        case 2: firstKey = GamepadKey::DpadRight; break;
        case 3: firstKey = GamepadKey::DpadRight; secondKey = GamepadKey::DpadDown; break;
        case 4: firstKey = GamepadKey::DpadDown; break;
        case 5: firstKey = GamepadKey::DpadDown; secondKey = GamepadKey::DpadLeft; break;
        case 6: firstKey = GamepadKey::DpadLeft; break;
        case 7: firstKey = GamepadKey::DpadLeft; secondKey = GamepadKey::DpadUp; break;
        default: break;
    }

    for (uint8_t d = static_cast<uint8_t>(GamepadKey::DpadUp); d <= static_cast<uint8_t>(GamepadKey::DpadRight); ++d) {
        if (static_cast<uint8_t>(firstKey) != d && static_cast<uint8_t>(secondKey) != d && m_prevGamepadStates.get(d)) {
            m_transferBuffer.push_back(KeyEvent{InputDevice::Gamepad, static_cast<GamepadKey>(d), false});
            m_prevGamepadStates.set(d, false);
        }
    }
    if (firstKey != GamepadKey::Count) {
        m_transferBuffer.push_back(KeyEvent{InputDevice::Gamepad, firstKey, true});
        m_prevGamepadStates.set(static_cast<size_t>(firstKey), true);
    }
    if (secondKey != GamepadKey::Count) {
        m_transferBuffer.push_back(KeyEvent{InputDevice::Gamepad, secondKey, true});
        m_prevGamepadStates.set(static_cast<size_t>(secondKey), true);
    }

    auto syncBtn = [&](GamepadKey key, bool pressed) {
        const size_t idx = static_cast<size_t>(key);
        if (m_prevGamepadStates.get(idx) != pressed) {
            m_prevGamepadStates.set(idx, pressed);
            m_transferBuffer.push_back(KeyEvent{InputDevice::Gamepad, key, pressed});
        }
    };

    const uint8_t face = static_cast<uint8_t>((b0 & 0xF0U) >> 4);
    syncBtn(GamepadKey::FaceLeft,  (face & 0x01U) != 0);
    syncBtn(GamepadKey::FaceDown,  (face & 0x02U) != 0);
    syncBtn(GamepadKey::FaceRight, (face & 0x04U) != 0);
    syncBtn(GamepadKey::FaceUp,    (face & 0x08U) != 0);

    syncBtn(GamepadKey::LeftBumper,      (b1 & 0x01U) != 0);
    syncBtn(GamepadKey::RightBumper,     (b1 & 0x02U) != 0);
    syncBtn(GamepadKey::MenuBack,        (b1 & 0x10U) != 0);
    syncBtn(GamepadKey::MenuStart,       (b1 & 0x20U) != 0);
    syncBtn(GamepadKey::LeftStickClick,  (b1 & 0x40U) != 0);
    syncBtn(GamepadKey::RightStickClick, (b1 & 0x80U) != 0);

    syncBtn(GamepadKey::Guide, (b2 & 0x01U) != 0);

    const float leftVal  = clampFloat(m_gamepadVibrationM[0].load(std::memory_order_relaxed), 0.0f, 1.0f);
    const float rightVal = clampFloat(m_gamepadVibrationM[1].load(std::memory_order_relaxed), 0.0f, 1.0f);
    const auto now = std::chrono::steady_clock::now();

    if (m_prevGamepadVibrationM[0] != leftVal ||
        m_prevGamepadVibrationM[1] != rightVal ||
        m_gamepadRefreshVibration <= now) {
        const uint8_t leftByte  = static_cast<uint8_t>(leftVal * 255.0f);
        const uint8_t rightByte = static_cast<uint8_t>(rightVal * 255.0f);
        const bool isBt = (report[0] == 0x31);

        std::vector<uint8_t> outReport;
        if (!isBt) {
            outReport.assign(48, 0);
            outReport[0] = 0x02;
            outReport[1] = 0x03;
            outReport[2] = 0x00;
            outReport[3] = rightByte;
            outReport[4] = leftByte;
        } else {
            outReport.assign(78, 0);
            outReport[0] = 0x31;
            outReport[1] = 0x02;
            outReport[2] = 0x03;
            outReport[3] = 0x00;
            outReport[4] = rightByte;
            outReport[5] = leftByte;

            const uint32_t crc = crc32DualsenseBt(outReport.data(), 74);
            outReport[74] = static_cast<uint8_t>(crc & 0xFFu);
            outReport[75] = static_cast<uint8_t>((crc >> 8) & 0xFFu);
            outReport[76] = static_cast<uint8_t>((crc >> 16) & 0xFFu);
            outReport[77] = static_cast<uint8_t>((crc >> 24) & 0xFFu);
        }

        HANDLE hWriteEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (hWriteEvent != nullptr) {
            OVERLAPPED writeOv{};
            writeOv.hEvent = hWriteEvent;

            DWORD written = 0;
            BOOL ok = WriteFile(
                m_savedHDevice,
                outReport.data(),
                static_cast<DWORD>(outReport.size()),
                &written,
                &writeOv
            );

            if (!ok && GetLastError() == ERROR_IO_PENDING) {
                if (WaitForSingleObject(hWriteEvent, 1) == WAIT_OBJECT_0) {
                    ok = GetOverlappedResult(m_savedHDevice, &writeOv, &written, FALSE);
                } else {
                    CancelIoEx(m_savedHDevice, &writeOv);
                    ok = FALSE;
                }
            }

            CloseHandle(hWriteEvent);

            if (ok) {
                m_prevGamepadVibrationM[0] = leftVal;
                m_prevGamepadVibrationM[1] = rightVal;
                m_gamepadRefreshVibration = now + std::chrono::milliseconds(400);
            }
        }
    }
}

void InputManager::parseSteamCtlr(const std::vector<uint8_t>&) {
    // searching for people that have steam controller for tests 
}

#endif

} // namespace termokit