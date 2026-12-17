#pragma once
#include <thread>
#include "termokit_types.h"
#include <atomic>

#if defined(__linux__)
    struct pw_thread_loop;
    struct pw_stream;
#endif

namespace termokit{

    constexpr size_t AUDIO_BUFFER_CAPACITY = 128;
    constexpr size_t AUDIO_MASK = AUDIO_BUFFER_CAPACITY - 1U;

    class AudioHandler{
        private:

        std::atomic<bool> m_isThreadRunning{false};
        std::atomic<bool> m_stopRequested{false};

        alignas(64) std::atomic<size_t> head{0};
        alignas(64) std::atomic<size_t> tail{0};

        alignas(64) std::array<AudioPacket, AUDIO_BUFFER_CAPACITY> buffer{};

        AudioFormat systemAudioFormat;

        #if defined(_WIN32)

        std::thread m_audioThread;

        void audioCycle();

        #elif defined(__linux__)

        ::pw_thread_loop* m_pwThreadLoop = nullptr;
        ::pw_stream* m_pwStream = nullptr;

        size_t m_packetOffset = 0;

        #endif

        public:

        ~AudioHandler() { stopThread(); }

        #if defined(__linux__)
            static void onPipeWireProcess(void* userdata);
        #endif

        void runThread();
        void stopThread();
        bool play(const uint8_t* audioData, size_t dataSizeInBytes, std::weak_ptr<std::atomic<bool>> done);
        void stopCurrent() { m_stopRequested.store(true, std::memory_order_release); }
        AudioFormat getAudioFormat(){ return systemAudioFormat; }

    };

} // namespace termokit