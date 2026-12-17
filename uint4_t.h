#pragma once

#include <cstdint>
#include <type_traits>

// 4-bit unsigned integer wrapped in a 1-byte struct with modulo-16 arithmetic.
struct alignas(1) uint4_t {
private:
    uint8_t m_val = 0;

    template <typename T>
    static constexpr uint8_t wrap(T v) noexcept {
        return static_cast<uint8_t>(static_cast<uint8_t>(v) & 0x0FU);
    }

public:
    constexpr uint4_t() noexcept = default;

    template <typename T, typename = typename std::enable_if<std::is_arithmetic<T>::value>::type>
    constexpr uint4_t(T v) noexcept : m_val(wrap(v)) {}

    constexpr uint4_t(const uint4_t&) noexcept = default;
    inline uint4_t& operator=(const uint4_t&) noexcept = default;

    constexpr operator uint8_t() const noexcept { return m_val; }

    template <typename T, typename = typename std::enable_if<std::is_arithmetic<T>::value>::type>
    inline uint4_t& operator=(T v) noexcept {
        m_val = wrap(v);
        return *this;
    }

    inline uint4_t& operator++() noexcept { m_val = wrap(m_val + 1); return *this; }
    inline uint4_t operator++(int) noexcept { uint4_t tmp = *this; ++(*this); return tmp; }
    inline uint4_t& operator--() noexcept { m_val = wrap(m_val - 1); return *this; }
    inline uint4_t operator--(int) noexcept { uint4_t tmp = *this; --(*this); return tmp; }

    template <typename T>
    inline uint4_t& operator+=(T rhs) noexcept { m_val = wrap(m_val + rhs); return *this; }

    template <typename T>
    inline uint4_t& operator-=(T rhs) noexcept { m_val = wrap(m_val - rhs); return *this; }

    template <typename T>
    inline uint4_t& operator*=(T rhs) noexcept { m_val = wrap(m_val * rhs); return *this; }

    template <typename T>
    inline uint4_t& operator/=(T rhs) noexcept {
        if (rhs != 0) m_val = wrap(m_val / rhs);
        return *this;
    }

    template <typename T>
    inline uint4_t& operator%=(T rhs) noexcept {
        if (rhs != 0) m_val = wrap(m_val % rhs);
        return *this;
    }

    template <typename T>
    inline uint4_t& operator&=(T rhs) noexcept { m_val = wrap(m_val & rhs); return *this; }

    template <typename T>
    inline uint4_t& operator|=(T rhs) noexcept { m_val = wrap(m_val | rhs); return *this; }

    template <typename T>
    inline uint4_t& operator^=(T rhs) noexcept { m_val = wrap(m_val ^ rhs); return *this; }

    template <typename T>
    inline uint4_t& operator<<=(T rhs) noexcept { m_val = wrap(m_val << rhs); return *this; }

    template <typename T>
    inline uint4_t& operator>>=(T rhs) noexcept { m_val = wrap(m_val >> rhs); return *this; }
};

static_assert(sizeof(uint4_t) == 1, "uint4_t must take exactly 1 byte of memory");