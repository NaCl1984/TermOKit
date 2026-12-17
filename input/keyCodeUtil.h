#pragma once

#include <cstdint>
#include "termokit_types.h"

#ifdef _WIN32
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
#elif defined(__linux__)
    #include <cstring>
#endif

namespace termokit {

#ifdef _WIN32

inline uint16_t ktc(MouseKey k) noexcept {
    switch (k) {
        case MouseKey::Left:   return static_cast<uint16_t>(FROM_LEFT_1ST_BUTTON_PRESSED);
        case MouseKey::Right:  return static_cast<uint16_t>(RIGHTMOST_BUTTON_PRESSED);
        case MouseKey::Middle: return static_cast<uint16_t>(FROM_LEFT_2ND_BUTTON_PRESSED);
        default:               return 0U;
    }
}

inline MouseKey ctkMouse(uint16_t buttonMask) noexcept {
    if ((buttonMask & FROM_LEFT_1ST_BUTTON_PRESSED) != 0U) return MouseKey::Left;
    if ((buttonMask & RIGHTMOST_BUTTON_PRESSED) != 0U)     return MouseKey::Right;
    if ((buttonMask & FROM_LEFT_2ND_BUTTON_PRESSED) != 0U) return MouseKey::Middle;
    return MouseKey::Count;
}

inline uint16_t ktc(KeyboardKey k) noexcept {
    switch (k) {
        case KeyboardKey::A: return static_cast<uint16_t>('A');
        case KeyboardKey::B: return static_cast<uint16_t>('B');
        case KeyboardKey::C: return static_cast<uint16_t>('C');
        case KeyboardKey::D: return static_cast<uint16_t>('D');
        case KeyboardKey::E: return static_cast<uint16_t>('E');
        case KeyboardKey::F: return static_cast<uint16_t>('F');
        case KeyboardKey::G: return static_cast<uint16_t>('G');
        case KeyboardKey::H: return static_cast<uint16_t>('H');
        case KeyboardKey::I: return static_cast<uint16_t>('I');
        case KeyboardKey::J: return static_cast<uint16_t>('J');
        case KeyboardKey::K: return static_cast<uint16_t>('K');
        case KeyboardKey::L: return static_cast<uint16_t>('L');
        case KeyboardKey::M: return static_cast<uint16_t>('M');
        case KeyboardKey::N: return static_cast<uint16_t>('N');
        case KeyboardKey::O: return static_cast<uint16_t>('O');
        case KeyboardKey::P: return static_cast<uint16_t>('P');
        case KeyboardKey::Q: return static_cast<uint16_t>('Q');
        case KeyboardKey::R: return static_cast<uint16_t>('R');
        case KeyboardKey::S: return static_cast<uint16_t>('S');
        case KeyboardKey::T: return static_cast<uint16_t>('T');
        case KeyboardKey::U: return static_cast<uint16_t>('U');
        case KeyboardKey::V: return static_cast<uint16_t>('V');
        case KeyboardKey::W: return static_cast<uint16_t>('W');
        case KeyboardKey::X: return static_cast<uint16_t>('X');
        case KeyboardKey::Y: return static_cast<uint16_t>('Y');
        case KeyboardKey::Z: return static_cast<uint16_t>('Z');

        case KeyboardKey::Num0: return static_cast<uint16_t>('0');
        case KeyboardKey::Num1: return static_cast<uint16_t>('1');
        case KeyboardKey::Num2: return static_cast<uint16_t>('2');
        case KeyboardKey::Num3: return static_cast<uint16_t>('3');
        case KeyboardKey::Num4: return static_cast<uint16_t>('4');
        case KeyboardKey::Num5: return static_cast<uint16_t>('5');
        case KeyboardKey::Num6: return static_cast<uint16_t>('6');
        case KeyboardKey::Num7: return static_cast<uint16_t>('7');
        case KeyboardKey::Num8: return static_cast<uint16_t>('8');
        case KeyboardKey::Num9: return static_cast<uint16_t>('9');

        case KeyboardKey::F1:  return static_cast<uint16_t>(VK_F1);
        case KeyboardKey::F2:  return static_cast<uint16_t>(VK_F2);
        case KeyboardKey::F3:  return static_cast<uint16_t>(VK_F3);
        case KeyboardKey::F4:  return static_cast<uint16_t>(VK_F4);
        case KeyboardKey::F5:  return static_cast<uint16_t>(VK_F5);
        case KeyboardKey::F6:  return static_cast<uint16_t>(VK_F6);
        case KeyboardKey::F7:  return static_cast<uint16_t>(VK_F7);
        case KeyboardKey::F8:  return static_cast<uint16_t>(VK_F8);
        case KeyboardKey::F9:  return static_cast<uint16_t>(VK_F9);
        case KeyboardKey::F10: return static_cast<uint16_t>(VK_F10);
        case KeyboardKey::F11: return static_cast<uint16_t>(VK_F11);
        case KeyboardKey::F12: return static_cast<uint16_t>(VK_F12);

        case KeyboardKey::Up:    return static_cast<uint16_t>(VK_UP);
        case KeyboardKey::Down:  return static_cast<uint16_t>(VK_DOWN);
        case KeyboardKey::Left:  return static_cast<uint16_t>(VK_LEFT);
        case KeyboardKey::Right: return static_cast<uint16_t>(VK_RIGHT);

        case KeyboardKey::Escape:    return static_cast<uint16_t>(VK_ESCAPE);
        case KeyboardKey::Space:     return static_cast<uint16_t>(VK_SPACE);
        case KeyboardKey::Shift:     return static_cast<uint16_t>(VK_SHIFT);
        case KeyboardKey::Ctrl:      return static_cast<uint16_t>(VK_CONTROL);
        case KeyboardKey::Alt:       return static_cast<uint16_t>(VK_MENU);
        case KeyboardKey::Tab:       return static_cast<uint16_t>(VK_TAB);
        case KeyboardKey::CapsLock:  return static_cast<uint16_t>(VK_CAPITAL);
        case KeyboardKey::Enter:     return static_cast<uint16_t>(VK_RETURN);
        case KeyboardKey::Backspace: return static_cast<uint16_t>(VK_BACK);
        case KeyboardKey::Tilde:     return static_cast<uint16_t>(VK_OEM_3);
        case KeyboardKey::Insert:    return static_cast<uint16_t>(VK_INSERT);
        case KeyboardKey::Delete:    return static_cast<uint16_t>(VK_DELETE);
        case KeyboardKey::Home:      return static_cast<uint16_t>(VK_HOME);
        case KeyboardKey::End:       return static_cast<uint16_t>(VK_END);
        case KeyboardKey::PageUp:    return static_cast<uint16_t>(VK_PRIOR);
        case KeyboardKey::PageDown:  return static_cast<uint16_t>(VK_NEXT);

        default: return 0U;
    }
}

inline KeyboardKey ctk(uint16_t vkCode) noexcept {
    switch (vkCode) {
        case 'A': return KeyboardKey::A;
        case 'B': return KeyboardKey::B;
        case 'C': return KeyboardKey::C;
        case 'D': return KeyboardKey::D;
        case 'E': return KeyboardKey::E;
        case 'F': return KeyboardKey::F;
        case 'G': return KeyboardKey::G;
        case 'H': return KeyboardKey::H;
        case 'I': return KeyboardKey::I;
        case 'J': return KeyboardKey::J;
        case 'K': return KeyboardKey::K;
        case 'L': return KeyboardKey::L;
        case 'M': return KeyboardKey::M;
        case 'N': return KeyboardKey::N;
        case 'O': return KeyboardKey::O;
        case 'P': return KeyboardKey::P;
        case 'Q': return KeyboardKey::Q;
        case 'R': return KeyboardKey::R;
        case 'S': return KeyboardKey::S;
        case 'T': return KeyboardKey::T;
        case 'U': return KeyboardKey::U;
        case 'V': return KeyboardKey::V;
        case 'W': return KeyboardKey::W;
        case 'X': return KeyboardKey::X;
        case 'Y': return KeyboardKey::Y;
        case 'Z': return KeyboardKey::Z;

        case '0': return KeyboardKey::Num0;
        case '1': return KeyboardKey::Num1;
        case '2': return KeyboardKey::Num2;
        case '3': return KeyboardKey::Num3;
        case '4': return KeyboardKey::Num4;
        case '5': return KeyboardKey::Num5;
        case '6': return KeyboardKey::Num6;
        case '7': return KeyboardKey::Num7;
        case '8': return KeyboardKey::Num8;
        case '9': return KeyboardKey::Num9;

        case VK_F1:  return KeyboardKey::F1;
        case VK_F2:  return KeyboardKey::F2;
        case VK_F3:  return KeyboardKey::F3;
        case VK_F4:  return KeyboardKey::F4;
        case VK_F5:  return KeyboardKey::F5;
        case VK_F6:  return KeyboardKey::F6;
        case VK_F7:  return KeyboardKey::F7;
        case VK_F8:  return KeyboardKey::F8;
        case VK_F9:  return KeyboardKey::F9;
        case VK_F10: return KeyboardKey::F10;
        case VK_F11: return KeyboardKey::F11;
        case VK_F12: return KeyboardKey::F12;

        case VK_UP:    return KeyboardKey::Up;
        case VK_DOWN:  return KeyboardKey::Down;
        case VK_LEFT:  return KeyboardKey::Left;
        case VK_RIGHT: return KeyboardKey::Right;

        case VK_ESCAPE:  return KeyboardKey::Escape;
        case VK_SPACE:   return KeyboardKey::Space;
        case VK_SHIFT:   return KeyboardKey::Shift;
        case VK_CONTROL: return KeyboardKey::Ctrl;
        case VK_MENU:    return KeyboardKey::Alt;
        case VK_TAB:     return KeyboardKey::Tab;
        case VK_CAPITAL: return KeyboardKey::CapsLock;
        case VK_RETURN:  return KeyboardKey::Enter;
        case VK_BACK:    return KeyboardKey::Backspace;
        case VK_OEM_3:   return KeyboardKey::Tilde;
        case VK_INSERT:  return KeyboardKey::Insert;
        case VK_DELETE:  return KeyboardKey::Delete;
        case VK_HOME:    return KeyboardKey::Home;
        case VK_END:     return KeyboardKey::End;
        case VK_PRIOR:   return KeyboardKey::PageUp;
        case VK_NEXT:    return KeyboardKey::PageDown;

        default: return KeyboardKey::Count;
    }
}

#elif defined(__linux__)

struct SeqView {
    const char* data;
    size_t size;

    constexpr SeqView(const char* s, size_t n) noexcept : data(s), size(n) {}

    template <size_t N>
    constexpr SeqView(const char (&lit)[N]) noexcept : data(lit), size(N - 1U) {}

    bool equals(const char* lit) const noexcept {
        const size_t n = std::strlen(lit);
        return size == n && std::memcmp(data, lit, n) == 0;
    }
};

inline const char* ktc(MouseKey k) noexcept {
    switch (k) {
        case MouseKey::Left:   return "0";
        case MouseKey::Middle: return "1";
        case MouseKey::Right:  return "2";
        default:               return "";
    }
}

inline MouseKey ctkMouse(SeqView code) noexcept {
    if (code.equals("0")) return MouseKey::Left;
    if (code.equals("1")) return MouseKey::Middle;
    if (code.equals("2")) return MouseKey::Right;
    return MouseKey::Count;
}

inline const char* ktc(KeyboardKey k) noexcept {
    switch (k) {
        case KeyboardKey::A: return "a";
        case KeyboardKey::B: return "b";
        case KeyboardKey::C: return "c";
        case KeyboardKey::D: return "d";
        case KeyboardKey::E: return "e";
        case KeyboardKey::F: return "f";
        case KeyboardKey::G: return "g";
        case KeyboardKey::H: return "h";
        case KeyboardKey::I: return "i";
        case KeyboardKey::J: return "j";
        case KeyboardKey::K: return "k";
        case KeyboardKey::L: return "l";
        case KeyboardKey::M: return "m";
        case KeyboardKey::N: return "n";
        case KeyboardKey::O: return "o";
        case KeyboardKey::P: return "p";
        case KeyboardKey::Q: return "q";
        case KeyboardKey::R: return "r";
        case KeyboardKey::S: return "s";
        case KeyboardKey::T: return "t";
        case KeyboardKey::U: return "u";
        case KeyboardKey::V: return "v";
        case KeyboardKey::W: return "w";
        case KeyboardKey::X: return "x";
        case KeyboardKey::Y: return "y";
        case KeyboardKey::Z: return "z";

        case KeyboardKey::Num0: return "0";
        case KeyboardKey::Num1: return "1";
        case KeyboardKey::Num2: return "2";
        case KeyboardKey::Num3: return "3";
        case KeyboardKey::Num4: return "4";
        case KeyboardKey::Num5: return "5";
        case KeyboardKey::Num6: return "6";
        case KeyboardKey::Num7: return "7";
        case KeyboardKey::Num8: return "8";
        case KeyboardKey::Num9: return "9";

        case KeyboardKey::F1:  return "\x1bOP";
        case KeyboardKey::F2:  return "\x1bOQ";
        case KeyboardKey::F3:  return "\x1bOR";
        case KeyboardKey::F4:  return "\x1bOS";
        case KeyboardKey::F5:  return "\x1b[15~";
        case KeyboardKey::F6:  return "\x1b[17~";
        case KeyboardKey::F7:  return "\x1b[18~";
        case KeyboardKey::F8:  return "\x1b[19~";
        case KeyboardKey::F9:  return "\x1b[20~";
        case KeyboardKey::F10: return "\x1b[21~";
        case KeyboardKey::F11: return "\x1b[23~";
        case KeyboardKey::F12: return "\x1b[24~";

        case KeyboardKey::Up:    return "\x1b[A";
        case KeyboardKey::Down:  return "\x1b[B";
        case KeyboardKey::Left:  return "\x1b[D";
        case KeyboardKey::Right: return "\x1b[C";

        case KeyboardKey::Escape:    return "\x1b";
        case KeyboardKey::Space:     return " ";
        case KeyboardKey::Tab:       return "\t";
        case KeyboardKey::Enter:     return "\r";
        case KeyboardKey::Backspace: return "\x7f";
        case KeyboardKey::Tilde:     return "`";
        case KeyboardKey::Insert:    return "\x1b[2~";
        case KeyboardKey::Delete:    return "\x1b[3~";
        case KeyboardKey::Home:      return "\x1b[H";
        case KeyboardKey::End:       return "\x1b[F";
        case KeyboardKey::PageUp:    return "\x1b[5~";
        case KeyboardKey::PageDown:  return "\x1b[6~";

        default: return "";
    }
}

inline KeyboardKey ctk(SeqView seq) noexcept {
    switch (seq.size) {
        case 1: {
            switch (seq.data[0]) {
                case 'a': case 'A': return KeyboardKey::A;
                case 'b': case 'B': return KeyboardKey::B;
                case 'c': case 'C': return KeyboardKey::C;
                case 'd': case 'D': return KeyboardKey::D;
                case 'e': case 'E': return KeyboardKey::E;
                case 'f': case 'F': return KeyboardKey::F;
                case 'g': case 'G': return KeyboardKey::G;
                case 'h': case 'H': return KeyboardKey::H;
                case 'i': case 'I': return KeyboardKey::I;
                case 'j': case 'J': return KeyboardKey::J;
                case 'k': case 'K': return KeyboardKey::K;
                case 'l': case 'L': return KeyboardKey::L;
                case 'm': case 'M': return KeyboardKey::M;
                case 'n': case 'N': return KeyboardKey::N;
                case 'o': case 'O': return KeyboardKey::O;
                case 'p': case 'P': return KeyboardKey::P;
                case 'q': case 'Q': return KeyboardKey::Q;
                case 'r': case 'R': return KeyboardKey::R;
                case 's': case 'S': return KeyboardKey::S;
                case 't': case 'T': return KeyboardKey::T;
                case 'u': case 'U': return KeyboardKey::U;
                case 'v': case 'V': return KeyboardKey::V;
                case 'w': case 'W': return KeyboardKey::W;
                case 'x': case 'X': return KeyboardKey::X;
                case 'y': case 'Y': return KeyboardKey::Y;
                case 'z': case 'Z': return KeyboardKey::Z;

                case '0': return KeyboardKey::Num0;
                case '1': return KeyboardKey::Num1;
                case '2': return KeyboardKey::Num2;
                case '3': return KeyboardKey::Num3;
                case '4': return KeyboardKey::Num4;
                case '5': return KeyboardKey::Num5;
                case '6': return KeyboardKey::Num6;
                case '7': return KeyboardKey::Num7;
                case '8': return KeyboardKey::Num8;
                case '9': return KeyboardKey::Num9;

                case '\x1b': return KeyboardKey::Escape;
                case ' ':    return KeyboardKey::Space;
                case '\t':   return KeyboardKey::Tab;
                case '\r':
                case '\n':   return KeyboardKey::Enter;
                case '\x7f':
                case '\b':   return KeyboardKey::Backspace;
                case '`':
                case '~':    return KeyboardKey::Tilde;

                default: return KeyboardKey::Count;
            }
        }
        case 3: {
            if (seq.equals("\x1bOP")) return KeyboardKey::F1;
            if (seq.equals("\x1bOQ")) return KeyboardKey::F2;
            if (seq.equals("\x1bOR")) return KeyboardKey::F3;
            if (seq.equals("\x1bOS")) return KeyboardKey::F4;

            if (seq.equals("\x1b[A")) return KeyboardKey::Up;
            if (seq.equals("\x1b[B")) return KeyboardKey::Down;
            if (seq.equals("\x1b[C")) return KeyboardKey::Right;
            if (seq.equals("\x1b[D")) return KeyboardKey::Left;

            if (seq.equals("\x1b[H")) return KeyboardKey::Home;
            if (seq.equals("\x1b[F")) return KeyboardKey::End;

            return KeyboardKey::Count;
        }
        case 4: {
            if (seq.equals("\x1b[2~")) return KeyboardKey::Insert;
            if (seq.equals("\x1b[3~")) return KeyboardKey::Delete;
            if (seq.equals("\x1b[5~")) return KeyboardKey::PageUp;
            if (seq.equals("\x1b[6~")) return KeyboardKey::PageDown;

            return KeyboardKey::Count;
        }
        case 5: {
            if (seq.equals("\x1b[15~")) return KeyboardKey::F5;
            if (seq.equals("\x1b[17~")) return KeyboardKey::F6;
            if (seq.equals("\x1b[18~")) return KeyboardKey::F7;
            if (seq.equals("\x1b[19~")) return KeyboardKey::F8;
            if (seq.equals("\x1b[20~")) return KeyboardKey::F9;
            if (seq.equals("\x1b[21~")) return KeyboardKey::F10;
            if (seq.equals("\x1b[23~")) return KeyboardKey::F11;
            if (seq.equals("\x1b[24~")) return KeyboardKey::F12;

            return KeyboardKey::Count;
        }
        default:
            return KeyboardKey::Count;
    }
}

#endif

} // namespace termokit