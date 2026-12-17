#pragma once

#if defined(__has_include)
    #if __has_include("render/renderer.h")
        #define TOK_HAS_RENDERER 1
    #else
        #define TOK_HAS_RENDERER 0
    #endif

    #if __has_include("input/keyboard.h")
        #define TOK_HAS_KEYBOARD 1
    #else
        #define TOK_HAS_KEYBOARD 0
    #endif

    #if __has_include("input/mouse.h")
        #define TOK_HAS_MOUSE 1
    #else
        #define TOK_HAS_MOUSE 0
    #endif

    #if __has_include("input/gamepad.h")
        #define TOK_HAS_GAMEPAD 1
    #else
        #define TOK_HAS_GAMEPAD 0
    #endif

    #if __has_include("audio/audioHandler.h")
        #define TOK_HAS_AUDIO 1
    #else
        #define TOK_HAS_AUDIO 0
    #endif
#else
    #define TOK_HAS_RENDERER 1
    #define TOK_HAS_KEYBOARD 1
    #define TOK_HAS_MOUSE 1
    #define TOK_HAS_GAMEPAD 1
    #define TOK_HAS_AUDIO 1
#endif