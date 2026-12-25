#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <string_view>

/**
 * Pure C++20 string wrapper with binary-identical layout across pure and JUCE targets,
 * plus optional seamless JUCE String/var interop when JUCE headers are included.
 */
struct SynthString
{
    std::string value;

    SynthString() = default;
    SynthString(const char* s)
        : value(s ? s : "") {}
    SynthString(std::string s)
        : value(std::move(s)) {}
    SynthString(std::string_view s)
        : value(s) {}

    SynthString& operator=(const char* s)
    {
        value = (s ? s : "");
        return *this;
    }

    SynthString& operator=(const std::string& s)
    {
        value = s;
        return *this;
    }

    SynthString& operator=(std::string_view s)
    {
        value.assign(s);
        return *this;
    }

    const char* c_str() const noexcept { return value.c_str(); }
    const char* toRawUTF8() const noexcept { return value.c_str(); }
    std::string toStdString() const { return value; }
    bool empty() const noexcept { return value.empty(); }
    bool isEmpty() const noexcept { return value.empty(); }
    bool isNotEmpty() const noexcept { return !value.empty(); }

    bool containsIgnoreCase(std::string_view needle) const noexcept
    {
        if (needle.empty())
            return true;
        auto it = std::search(
            value.begin(), value.end(),
            needle.begin(), needle.end(),
            [](char a, char b) {
                return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
            });
        return it != value.end();
    }

    bool operator==(const SynthString& other) const noexcept { return value == other.value; }
    bool operator!=(const SynthString& other) const noexcept { return value != other.value; }
    bool operator==(const char* other) const noexcept { return value == (other ? other : ""); }
    bool operator!=(const char* other) const noexcept { return !(*this == other); }
    bool operator==(const std::string& other) const noexcept { return value == other; }
    bool operator!=(const std::string& other) const noexcept { return value != other; }
};
