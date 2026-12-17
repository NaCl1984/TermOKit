#pragma once
#include "uint4_t.h"
#include <string>
#include "termokit_types.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>


namespace termokit{
    namespace utils{

// 
// Color utils
//
    inline std::string fgclr(uint4_t paletteIdx) {
    return "\x1b[38;5;" + std::to_string(paletteIdx) + "m";
    }

    inline std::string bgclr(uint4_t paletteIdx) {
        return "\x1b[48;5;" + std::to_string(paletteIdx) + "m";
    }

    inline std::string fgclr(ColorRGB rgb) {
        return "\x1b[38;2;" +
            std::to_string(rgb.r) + ";" +
            std::to_string(rgb.g) + ";" +
            std::to_string(rgb.b) + "m";
    }

    inline std::string bgclr(ColorRGB rgb) {
        return "\x1b[48;2;" +
            std::to_string(rgb.r) + ";" +
            std::to_string(rgb.g) + ";" +
            std::to_string(rgb.b) + "m";
    }

    inline std::string resetClr() {
        return "\x1b[0m";
    }


// 
// Audio utils
//
    inline size_t sampleBytes(AudioFormat f) noexcept {
        switch (f.getSampleFormat()) {
            case AudioSampleFormat::Uint8:   return 1;
            case AudioSampleFormat::Int16:   return 2;
            case AudioSampleFormat::Float32: return 4;
            default:                         return 0;
        }
    }

    inline size_t channelCount(AudioFormat f) noexcept {
        switch (f.getChannelLayout()) {
            case AudioChannelLayout::Mono:   return 1;
            case AudioChannelLayout::Stereo: return 2;
            default:                         return 0;
        }
    }

    inline uint64_t sampleRateHz(AudioFormat f) noexcept {
        switch (f.getSampleRate()) {
            case AudioSampleRate::Hz8000:  return 8000;
            case AudioSampleRate::Hz16000: return 16000;
            case AudioSampleRate::Hz22050: return 22050;
            case AudioSampleRate::Hz24000: return 24000;
            case AudioSampleRate::Hz44100: return 44100;
            case AudioSampleRate::Hz48000: return 48000;
            default:                       return 0;
        }
    }

    inline size_t calcAudioConvertSize(size_t srcSize, AudioFormat srcFormat, AudioFormat destFormat) noexcept {
        if (srcSize == 0) {
            return 0;
        }
        if (srcFormat.rawData == destFormat.rawData) {
            return srcSize;
        }

        const size_t srcBps = sampleBytes(srcFormat);
        const size_t srcCh  = channelCount(srcFormat);
        const uint64_t srcHz = sampleRateHz(srcFormat);

        const size_t destBps = sampleBytes(destFormat);
        const size_t destCh  = channelCount(destFormat);
        const uint64_t destHz = sampleRateHz(destFormat);

        if (srcBps == 0 || srcCh == 0 || srcHz == 0 || destBps == 0 || destCh == 0 || destHz == 0) {
            return 0;
        }

        const size_t srcFrameBytes  = srcBps * srcCh;
        const size_t destFrameBytes = destBps * destCh;

        if (srcHz == destHz) {
            const size_t frames = (srcSize + srcFrameBytes - 1) / srcFrameBytes;
            return frames * destFrameBytes;
        }

        const long double frames = static_cast<long double>(srcSize) / static_cast<long double>(srcFrameBytes);
        const long double outFrames = frames * static_cast<long double>(destHz) / static_cast<long double>(srcHz);
        const size_t ceilFrames = static_cast<size_t>(outFrames) +
            (outFrames > static_cast<long double>(static_cast<size_t>(outFrames)) ? 1 : 0);

        return ceilFrames * destFrameBytes;
    }

    namespace detail {

    inline float sampleToFloat(const uint8_t* p, AudioSampleFormat fmt) noexcept {
        switch (fmt) {
            case AudioSampleFormat::Uint8: {
                // [0..255] -> [-1.0, ~1.0]
                return (static_cast<float>(p[0]) - 128.0f) / 128.0f;
            }
            case AudioSampleFormat::Int16: {
                int16_t s = 0;
                std::memcpy(&s, p, sizeof(s));
                return static_cast<float>(s) / 32768.0f;
            }
            case AudioSampleFormat::Float32: {
                float s = 0.0f;
                std::memcpy(&s, p, sizeof(s));
                return s;
            }
            default:
                return 0.0f;
        }
    }

    inline void floatToSample(float v, uint8_t* p, AudioSampleFormat fmt) noexcept {
        switch (fmt) {
            case AudioSampleFormat::Uint8: {
                const float clamped = std::max(-1.f, std::min(1.f, v));
                const uint8_t out = static_cast<uint8_t>(std::max(0.f, std::min(255.f, clamped * 128.0f + 128.0f)));
                p[0] = out;
                break;
            }
            case AudioSampleFormat::Int16: {
                const float clamped = std::max(-1.f, std::min(1.f, v));;
                const float scaled = clamped >= 0.0f ? (clamped * 32767.0f) : (clamped * 32768.0f);
                const int16_t out = static_cast<int16_t>(std::max(-32768.f, std::min(32767.f, scaled))); 
                std::memcpy(p, &out, sizeof(out));
                break;
            }
            case AudioSampleFormat::Float32: {
                std::memcpy(p, &v, sizeof(v));
                break;
            }
            default:
                break;
        }
    }

    inline void readFrameFloat(const uint8_t* framePtr, AudioFormat fmt, float& l, float& r) noexcept {
        const size_t bps = sampleBytes(fmt);
        const AudioSampleFormat sfmt = fmt.getSampleFormat();
        if (fmt.getChannelLayout() == AudioChannelLayout::Mono) {
            l = sampleToFloat(framePtr, sfmt);
            r = l;
        } else {
            l = sampleToFloat(framePtr, sfmt);
            r = sampleToFloat(framePtr + bps, sfmt);
        }
    }

    inline void writeFrameFloat(uint8_t* framePtr, AudioFormat fmt, float l, float r) noexcept {
        const size_t bps = sampleBytes(fmt);
        const AudioSampleFormat sfmt = fmt.getSampleFormat();
        if (fmt.getChannelLayout() == AudioChannelLayout::Mono) {
            floatToSample(0.5f * (l + r), framePtr, sfmt);
        } else {
            floatToSample(l, framePtr, sfmt);
            floatToSample(r, framePtr + bps, sfmt);
        }
    }

    } // namespace detail

    inline void convertAudioFormat(
        const uint8_t* src,
        const size_t srcSize,
        const AudioFormat srcFormat,
        uint8_t* dest,
        const size_t destSize,
        const AudioFormat destFormat
    ) noexcept {
        if (src == nullptr || dest == nullptr || srcSize == 0 || destSize == 0) {
            return;
        }

        const size_t requiredSize = calcAudioConvertSize(srcSize, srcFormat, destFormat);
        if (requiredSize == 0 || destSize < requiredSize) {
            return;
        }

        if (srcFormat.rawData == destFormat.rawData) {
            std::memcpy(dest, src, srcSize);
            return;
        }

        const size_t srcBps = sampleBytes(srcFormat);
        const size_t srcCh  = channelCount(srcFormat);
        const size_t srcHz  = static_cast<size_t>(sampleRateHz(srcFormat));

        const size_t dstBps = sampleBytes(destFormat);
        const size_t dstCh  = channelCount(destFormat);
        const size_t dstHz  = static_cast<size_t>(sampleRateHz(destFormat));

        const size_t srcFrameBytes = srcBps * srcCh;
        const size_t dstFrameBytes = dstBps * dstCh;

        const size_t srcFrames = srcSize / srcFrameBytes;
        const size_t dstFrames = requiredSize / dstFrameBytes;
        if (srcFrames == 0 || dstFrames == 0) {
            return;
        }

        const double step = (srcHz == dstHz)
            ? 1.0
            : (static_cast<double>(srcHz) / static_cast<double>(dstHz));

        for (size_t i = 0; i < dstFrames; ++i) {
            uint8_t* outFrame = dest + i * dstFrameBytes;

            if (srcHz == dstHz) {
                const size_t idx = std::min(i, srcFrames - 1);
                float l = 0.0f, r = 0.0f;
                detail::readFrameFloat(src + idx * srcFrameBytes, srcFormat, l, r);
                detail::writeFrameFloat(outFrame, destFormat, l, r);
            } else {
                const double pos = static_cast<double>(i) * step;
                const size_t idx0 = std::min(static_cast<size_t>(pos), srcFrames - 1);
                const size_t idx1 = std::min(idx0 + 1, srcFrames - 1);
                const float frac = static_cast<float>(pos - static_cast<double>(idx0));

                float l0 = 0.0f, r0 = 0.0f;
                float l1 = 0.0f, r1 = 0.0f;
                detail::readFrameFloat(src + idx0 * srcFrameBytes, srcFormat, l0, r0);
                detail::readFrameFloat(src + idx1 * srcFrameBytes, srcFormat, l1, r1);

                const float l = l0 + (l1 - l0) * frac;
                const float r = r0 + (r1 - r0) * frac;
                detail::writeFrameFloat(outFrame, destFormat, l, r);
            }
        }
    }

    } // namespace utils
} // namespace termokit