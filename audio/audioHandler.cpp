#include "audio/audioHandler.h"

#include <atomic>
#include <cstring>

#if _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <combaseapi.h>

#pragma comment(lib, "Ole32.lib")


#elif defined(__linux__)

#include <pipewire/pipewire.h>
#include <spa/param/audio/raw.h>
#include <spa/param/audio/format-utils.h>
#include <spa/pod/builder.h>

#endif

namespace termokit{

#if defined(_WIN32)
    void AudioHandler::audioCycle() {
            HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            const bool com_initialized = SUCCEEDED(hr);
            if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
                return;
            }

            IMMDeviceEnumerator* pEnum = nullptr;
            IMMDevice* pDevice = nullptr;
            IAudioClient* pClient = nullptr;
            IAudioRenderClient* pRender = nullptr;
            WAVEFORMATEX* pwfx = nullptr;
            HANDLE hEvent = nullptr;
            UINT32 bufferFrames = 0;
            size_t frameBytes = 0;
            bool initialized = false;

            hr = CoCreateInstance(
                __uuidof(MMDeviceEnumerator),
                nullptr,
                CLSCTX_ALL,
                __uuidof(IMMDeviceEnumerator),
                reinterpret_cast<void**>(&pEnum)
            );

            if (SUCCEEDED(hr) && pEnum) {
                hr = pEnum->GetDefaultAudioEndpoint(eRender, eConsole, &pDevice);
            }
            if (SUCCEEDED(hr) && pDevice) {
                hr = pDevice->Activate(
                    __uuidof(IAudioClient),
                    CLSCTX_ALL,
                    nullptr,
                    reinterpret_cast<void**>(&pClient)
                );
            }
            if (SUCCEEDED(hr) && pClient) {
                hr = pClient->GetMixFormat(&pwfx);
            }
            if (SUCCEEDED(hr) && pwfx) {
                size_t sampleSz = 0;
                if (pwfx->wFormatTag == WAVE_FORMAT_PCM) {
                    if (pwfx->wBitsPerSample == 8) sampleSz = 1;
                    else if (pwfx->wBitsPerSample == 16) sampleSz = 2;
                } else if (pwfx->wFormatTag == WAVE_FORMAT_IEEE_FLOAT && pwfx->wBitsPerSample == 32) {
                    sampleSz = 4;
                } else if (pwfx->wFormatTag == WAVE_FORMAT_EXTENSIBLE && pwfx->cbSize >= sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX)) {
                    const auto* pExt = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(pwfx);
                    if (pExt->SubFormat == KSDATAFORMAT_SUBTYPE_PCM) {
                        if (pwfx->wBitsPerSample == 8) sampleSz = 1;
                        else if (pwfx->wBitsPerSample == 16) sampleSz = 2;
                    } else if (pExt->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT && pwfx->wBitsPerSample == 32) {
                        sampleSz = 4;
                    }
                }

                frameBytes = sampleSz * static_cast<size_t>(pwfx->nChannels);
                hEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
                if (!hEvent) {
                    hr = E_FAIL;
                }
            }
            if (SUCCEEDED(hr) && frameBytes > 0) {
                const REFERENCE_TIME bufferDuration = 150000;
                hr = pClient->Initialize(
                    AUDCLNT_SHAREMODE_SHARED,
                    AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
                    bufferDuration,
                    0,
                    pwfx,
                    nullptr
                );
            }
            if (SUCCEEDED(hr)) {
                hr = pClient->SetEventHandle(hEvent);
            }
            if (SUCCEEDED(hr)) {
                hr = pClient->GetBufferSize(&bufferFrames);
            }
            if (SUCCEEDED(hr)) {
                hr = pClient->GetService(
                    __uuidof(IAudioRenderClient),
                    reinterpret_cast<void**>(&pRender)
                );
            }
            if (SUCCEEDED(hr) && pRender) {
                hr = pClient->Start();
            }
            if (SUCCEEDED(hr)) {
                initialized = true;
            }

            AudioPacket currentPacket{};
            size_t currentCursor = 0;

            auto dropCurrentPacket = [&]() noexcept {
                if (currentPacket.data != nullptr) {
                    currentPacket.markDone();
                }
                currentPacket = AudioPacket{};
                currentCursor = 0;
            };

            auto popNextPacket = [&](AudioPacket& out) noexcept -> bool {
                const size_t t = tail.load(std::memory_order_relaxed);
                const size_t h = head.load(std::memory_order_acquire);
                if (t == h) {
                    return false;
                }
                out = std::move(buffer[t]);
                tail.store((t + 1U) & AUDIO_MASK, std::memory_order_release);
                return true;
            };

            while (initialized && m_isThreadRunning.load(std::memory_order_acquire)) {
                if (m_stopRequested.exchange(false, std::memory_order_acq_rel)) {
                    dropCurrentPacket();
                }

                const DWORD waitRes = WaitForSingleObject(hEvent, 100);
                if (!m_isThreadRunning.load(std::memory_order_acquire)) {
                    break;
                }
                if (waitRes != WAIT_OBJECT_0) {
                    continue;
                }

                if (m_stopRequested.exchange(false, std::memory_order_acq_rel)) {
                    dropCurrentPacket();
                }

                UINT32 padding = 0;
                if (FAILED(pClient->GetCurrentPadding(&padding))) {
                    break;
                }

                const UINT32 avail = (bufferFrames > padding) ? (bufferFrames - padding) : 0;
                if (avail == 0) {
                    continue;
                }

                BYTE* pData = nullptr;
                if (FAILED(pRender->GetBuffer(avail, &pData))) {
                    break;
                }

                size_t outOffsetBytes = 0;
                const size_t targetBytes = static_cast<size_t>(avail) * frameBytes;

                while (outOffsetBytes < targetBytes) {
                    if (currentPacket.data == nullptr || currentCursor >= currentPacket.size_bytes) {
                        if (currentPacket.data != nullptr) {
                            dropCurrentPacket();
                        }

                        AudioPacket nextPacket{};
                        if (!popNextPacket(nextPacket)) {
                            break;
                        }
                        currentPacket = std::move(nextPacket);
                        currentCursor = 0;

                        if (currentPacket.data == nullptr || currentPacket.size_bytes == 0) {
                            dropCurrentPacket();
                            continue;
                        }
                    }

                    const size_t remPacketBytes = currentPacket.size_bytes - currentCursor;
                    const size_t remOutBytes = targetBytes - outOffsetBytes;
                    const size_t copyBytes = (remPacketBytes < remOutBytes) ? remPacketBytes : remOutBytes;

                    std::memcpy(pData + outOffsetBytes, currentPacket.data + currentCursor, copyBytes);
                    currentCursor += copyBytes;
                    outOffsetBytes += copyBytes;

                    if (currentCursor >= currentPacket.size_bytes) {
                        dropCurrentPacket();
                    }
                }

                if (outOffsetBytes < targetBytes) {
                    std::memset(pData + outOffsetBytes, 0, targetBytes - outOffsetBytes);
                }

                pRender->ReleaseBuffer(avail, 0);
            }

            dropCurrentPacket();

            if (pClient) pClient->Stop();
            if (pRender) pRender->Release();
            if (pwfx) CoTaskMemFree(pwfx);
            if (pClient) pClient->Release();
            if (pDevice) pDevice->Release();
            if (pEnum) pEnum->Release();
            if (hEvent) CloseHandle(hEvent);

            if (com_initialized) {
                CoUninitialize();
            }
        }

#elif defined(__linux__)

namespace {

const pw_stream_events kStreamEvents = {
    .version = PW_VERSION_STREAM_EVENTS,
    .process = &AudioHandler::onPipeWireProcess,
};

} // namespace

void AudioHandler::onPipeWireProcess(void* userdata) {
    auto* self = static_cast<AudioHandler*>(userdata);
    if (!self || !self->m_pwStream) {
        return;
    }

    pw_buffer* pwBuf = pw_stream_dequeue_buffer(self->m_pwStream);
    if (!pwBuf) {
        return;
    }

    spa_buffer* buf = pwBuf->buffer;
    auto* dst = static_cast<uint8_t*>(buf->datas[0].data);
    if (!dst) {
        pw_stream_queue_buffer(self->m_pwStream, pwBuf);
        return;
    }

    constexpr uint32_t kStride = sizeof(float) * 2U;
    uint32_t targetBytes = buf->datas[0].maxsize;
    if (pwBuf->requested > 0) {
        const uint64_t reqBytes = static_cast<uint64_t>(pwBuf->requested) * kStride;
        if (reqBytes < targetBytes) {
            targetBytes = static_cast<uint32_t>(reqBytes);
        }
    }

    size_t h = self->head.load(std::memory_order_acquire);
    size_t t = self->tail.load(std::memory_order_acquire);

    if (self->m_stopRequested.exchange(false, std::memory_order_acq_rel)) {
        self->m_packetOffset = 0;
        if (t != h) {
            self->buffer[t].markDone();
            t = (t + 1U) & AUDIO_MASK;
            self->tail.store(t, std::memory_order_release);
        }
    }

    uint32_t written = 0;
    while (written < targetBytes && t != h) {
        AudioPacket& pkt = self->buffer[t];

        if (!pkt.data || self->m_packetOffset >= pkt.size_bytes) {
            pkt.markDone();
            self->m_packetOffset = 0;
            t = (t + 1U) & AUDIO_MASK;
            self->tail.store(t, std::memory_order_release);
            continue;
        }

        const size_t avail = pkt.size_bytes - self->m_packetOffset;
        const size_t need = static_cast<size_t>(targetBytes - written);
        const size_t chunk = (avail < need) ? avail : need;

        std::memcpy(dst + written, pkt.data + self->m_packetOffset, chunk);
        self->m_packetOffset += chunk;
        written += static_cast<uint32_t>(chunk);

        if (self->m_packetOffset >= pkt.size_bytes) {
            pkt.markDone();
            self->m_packetOffset = 0;
            t = (t + 1U) & AUDIO_MASK;
            self->tail.store(t, std::memory_order_release);
        }
    }

    if (written < targetBytes) {
        std::memset(dst + written, 0, targetBytes - written);
    }

    if (buf->datas[0].chunk) {
        buf->datas[0].chunk->offset = 0;
        buf->datas[0].chunk->stride = static_cast<int32_t>(kStride);
        buf->datas[0].chunk->size = targetBytes;
    }

    pw_stream_queue_buffer(self->m_pwStream, pwBuf);
}

#endif

    void AudioHandler::runThread() {
        if (m_isThreadRunning.exchange(true, std::memory_order_acq_rel)) {
            return;
        }

        #if defined(_WIN32)

        {
            HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
            const bool com_initialized = SUCCEEDED(hr);
            if (SUCCEEDED(hr) || hr == RPC_E_CHANGED_MODE) {
                IMMDeviceEnumerator* pEnum = nullptr;
                IMMDevice* pDevice = nullptr;
                IAudioClient* pClient = nullptr;
                WAVEFORMATEX* pwfx = nullptr;

                hr = CoCreateInstance(
                    __uuidof(MMDeviceEnumerator),
                    nullptr,
                    CLSCTX_ALL,
                    __uuidof(IMMDeviceEnumerator),
                    reinterpret_cast<void**>(&pEnum)
                );
                if (SUCCEEDED(hr) && pEnum) {
                    hr = pEnum->GetDefaultAudioEndpoint(eRender, eConsole, &pDevice);
                }
                if (SUCCEEDED(hr) && pDevice) {
                    hr = pDevice->Activate(
                        __uuidof(IAudioClient),
                        CLSCTX_ALL,
                        nullptr,
                        reinterpret_cast<void**>(&pClient)
                    );
                }
                if (SUCCEEDED(hr) && pClient) {
                    hr = pClient->GetMixFormat(&pwfx);
                }
                if (SUCCEEDED(hr) && pwfx) {
                    AudioSampleRate rate = AudioSampleRate::None;
                    switch (pwfx->nSamplesPerSec) {
                        case 8000:  rate = AudioSampleRate::Hz8000;  break;
                        case 16000: rate = AudioSampleRate::Hz16000; break;
                        case 22050: rate = AudioSampleRate::Hz22050; break;
                        case 24000: rate = AudioSampleRate::Hz24000; break;
                        case 44100: rate = AudioSampleRate::Hz44100; break;
                        case 48000: rate = AudioSampleRate::Hz48000; break;
                        default:    rate = AudioSampleRate::None;    break;
                    }

                    const AudioChannelLayout layout =
                        (pwfx->nChannels == 1) ? AudioChannelLayout::Mono :
                        (pwfx->nChannels == 2) ? AudioChannelLayout::Stereo :
                                                AudioChannelLayout::None;

                    AudioSampleFormat sampleFmt = AudioSampleFormat::None;
                    if (pwfx->wFormatTag == WAVE_FORMAT_PCM) {
                        if (pwfx->wBitsPerSample == 8) {
                            sampleFmt = AudioSampleFormat::Uint8;
                        } else if (pwfx->wBitsPerSample == 16) {
                            sampleFmt = AudioSampleFormat::Int16;
                        }
                    } else if (pwfx->wFormatTag == WAVE_FORMAT_IEEE_FLOAT && pwfx->wBitsPerSample == 32) {
                        sampleFmt = AudioSampleFormat::Float32;
                    } else if (pwfx->wFormatTag == WAVE_FORMAT_EXTENSIBLE && pwfx->cbSize >= sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX)) {
                        const auto* pExt = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(pwfx);
                        if (pExt->SubFormat == KSDATAFORMAT_SUBTYPE_PCM) {
                            if (pwfx->wBitsPerSample == 8) {
                                sampleFmt = AudioSampleFormat::Uint8;
                            } else if (pwfx->wBitsPerSample == 16) {
                                sampleFmt = AudioSampleFormat::Int16;
                            }
                        } else if (pExt->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT && pwfx->wBitsPerSample == 32) {
                            sampleFmt = AudioSampleFormat::Float32;
                        }
                    }

                    systemAudioFormat = AudioFormat(rate, sampleFmt, layout);
                    CoTaskMemFree(pwfx);
                }

                if (pClient) pClient->Release();
                if (pDevice) pDevice->Release();
                if (pEnum) pEnum->Release();

                if (com_initialized) {
                    CoUninitialize();
                }
            }
        }

        if (m_audioThread.joinable()) {
            m_audioThread.join();
        }
        m_audioThread = std::thread(&AudioHandler::audioCycle, this);

        #elif defined (__linux__)

        systemAudioFormat = AudioFormat(AudioSampleRate::Hz48000, AudioSampleFormat::Float32, AudioChannelLayout::Stereo);

        pw_init(nullptr, nullptr);

        m_pwThreadLoop = pw_thread_loop_new("termokit-audio", nullptr);
        if (!m_pwThreadLoop) {
            pw_deinit();
            return;
        }

        pw_thread_loop_lock(m_pwThreadLoop);

        pw_properties* props = pw_properties_new(
            PW_KEY_MEDIA_TYPE, "Audio",
            PW_KEY_MEDIA_CATEGORY, "Playback",
            PW_KEY_MEDIA_ROLE, "Game",
            nullptr
        );

        m_pwStream = pw_stream_new_simple(
            pw_thread_loop_get_loop(m_pwThreadLoop),
            "termokit-playback",
            props,
            &kStreamEvents,
            this
        );

        if (!m_pwStream) {
            pw_thread_loop_unlock(m_pwThreadLoop);
            pw_thread_loop_destroy(m_pwThreadLoop);
            m_pwThreadLoop = nullptr;
            pw_deinit();
            return;
        }

        uint8_t podBuf[1024];
        spa_pod_builder builder = SPA_POD_BUILDER_INIT(podBuf, sizeof(podBuf));
        spa_audio_info_raw audioInfo = SPA_AUDIO_INFO_RAW_INIT(
            .format = SPA_AUDIO_FORMAT_F32,
            .rate = 48000,
            .channels = 2
        );
        const spa_pod* params[1];
        params[0] = spa_format_audio_raw_build(&builder, SPA_PARAM_EnumFormat, &audioInfo);

        const int res = pw_stream_connect(
            m_pwStream,
            PW_DIRECTION_OUTPUT,
            PW_ID_ANY,
            static_cast<pw_stream_flags>(PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS),
            params,
            1
        );

        pw_thread_loop_unlock(m_pwThreadLoop);

        if (res < 0) {
            stopThread();
            return;
        }

        m_isThreadRunning.store(true, std::memory_order_release);
        if (pw_thread_loop_start(m_pwThreadLoop) < 0) {
            m_isThreadRunning.store(false, std::memory_order_release);
            stopThread();
        }

        #endif

    }

    void AudioHandler::stopThread(){
        if (!m_isThreadRunning.exchange(false, std::memory_order_acq_rel)) return;
        
        #if defined (_WIN32)

        if (m_audioThread.joinable()) {
            m_audioThread.join();
        }

        #elif defined(__linux__)

        if (m_pwThreadLoop) {
            pw_thread_loop_stop(m_pwThreadLoop);
            pw_thread_loop_lock(m_pwThreadLoop);

            if (m_pwStream) {
                pw_stream_destroy(m_pwStream);
                m_pwStream = nullptr;
            }

            pw_thread_loop_unlock(m_pwThreadLoop);
            pw_thread_loop_destroy(m_pwThreadLoop);
            m_pwThreadLoop = nullptr;
        }

        pw_deinit();

        #endif
        
    }

    bool AudioHandler::play(const uint8_t* audioData, size_t dataSizeInBytes, std::weak_ptr<std::atomic<bool>> done){
        if(dataSizeInBytes == 0) return false;
        size_t h = head.load(std::memory_order_relaxed);
        const size_t t = tail.load(std::memory_order_acquire);


        if(((h + 1U) & AUDIO_MASK) != t){
            AudioPacket pkg{audioData, dataSizeInBytes, done};
            buffer[h] = std::move(pkg);
            h = (h + 1U) & AUDIO_MASK;
            head.store(h, std::memory_order_release);
        } else {
            return false;
        }

        return true;
    }

} // namespace termokit