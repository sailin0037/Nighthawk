#pragma once
// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — String.hpp
// UTF-8 ↔ UTF-16 conversion utilities. No std::string heap allocation on hot path.
// Fixed-size string buffer for paths, labels, status text.
// ═══════════════════════════════════════════════════════════════════════════════
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <string_view>
#include <cstring>
#include <cstdint>
#include <cassert>

namespace Nighthawk::Str {

// ── UTF-8 → UTF-16 (writes into caller-supplied wchar_t buffer) ───────────────
inline int Utf8ToWide(const char* src, int srcLen, wchar_t* dst, int dstCap) noexcept {
    if (!src || srcLen == 0) { if (dst && dstCap > 0) dst[0] = L'\0'; return 0; }
    int result = MultiByteToWideChar(CP_UTF8, 0, src, srcLen, dst, dstCap);
    if (result > 0 && result < dstCap) dst[result] = L'\0';
    return result;
}

// ── UTF-16 → UTF-8 (writes into caller-supplied char buffer) ─────────────────
inline int WideToUtf8(const wchar_t* src, int srcLen, char* dst, int dstCap) noexcept {
    if (!src || srcLen == 0) { if (dst && dstCap > 0) dst[0] = '\0'; return 0; }
    int result = WideCharToMultiByte(CP_UTF8, 0, src, srcLen, dst, dstCap, nullptr, nullptr);
    if (result > 0 && result < dstCap) dst[result] = '\0';
    return result;
}

// ── Stack-local wide string from UTF-8 ───────────────────────────────────────
// Usage: auto ws = Nighthawk::Str::ToWide<260>(utf8_path);
// Access via ws.c_str()
template<int N>
struct WideStack {
    wchar_t buf[N] = {};
    explicit WideStack(std::string_view sv) noexcept {
        Utf8ToWide(sv.data(), static_cast<int>(sv.size()), buf, N);
    }
    [[nodiscard]] const wchar_t* c_str() const noexcept { return buf; }
    [[nodiscard]] std::wstring_view view()  const noexcept { return { buf }; }
};

template<int N>
[[nodiscard]] WideStack<N> ToWide(std::string_view sv) noexcept { return WideStack<N>(sv); }

// ── Stack-local UTF-8 string from wide ───────────────────────────────────────
template<int N>
struct Utf8Stack {
    char buf[N] = {};
    explicit Utf8Stack(std::wstring_view sv) noexcept {
        WideToUtf8(sv.data(), static_cast<int>(sv.size()), buf, N);
    }
    [[nodiscard]] const char*      c_str() const noexcept { return buf; }
    [[nodiscard]] std::string_view view()  const noexcept { return { buf }; }
};

template<int N>
[[nodiscard]] Utf8Stack<N> ToUtf8(std::wstring_view sv) noexcept { return Utf8Stack<N>(sv); }

// ── Fixed-capacity string (no heap) ──────────────────────────────────────────
template<size_t N>
class FixedString {
    char     m_data[N] = {};
    uint16_t m_len     = 0;

public:
    FixedString() noexcept = default;

    explicit FixedString(std::string_view sv) noexcept { Assign(sv); }

    void Assign(std::string_view sv) noexcept {
        m_len = static_cast<uint16_t>(std::min(sv.size(), N - 1));
        memcpy(m_data, sv.data(), m_len);
        m_data[m_len] = '\0';
    }

    void Append(std::string_view sv) noexcept {
        size_t avail = N - 1 - m_len;
        size_t copy  = std::min(sv.size(), avail);
        memcpy(m_data + m_len, sv.data(), copy);
        m_len += static_cast<uint16_t>(copy);
        m_data[m_len] = '\0';
    }

    void Clear() noexcept { m_len = 0; m_data[0] = '\0'; }

    [[nodiscard]] const char*      c_str()    const noexcept { return m_data; }
    [[nodiscard]] std::string_view view()     const noexcept { return { m_data, m_len }; }
    [[nodiscard]] size_t           size()     const noexcept { return m_len; }
    [[nodiscard]] bool             empty()    const noexcept { return m_len == 0; }
    [[nodiscard]] char             operator[](size_t i) const noexcept { return m_data[i]; }
};

} // namespace Nighthawk::Str
