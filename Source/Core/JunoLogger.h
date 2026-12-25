#pragma once

#include <cstdio>
#include <string>
#include <string_view>

/**
 * JunoLogger
 *
 * Provides structured logging for the JUNiO 601.
 * Supports categories and severity levels without requiring JUCE.
 */
namespace JunoLogger
{

enum class Level
{
    Debug,
    Info,
    Warning,
    Error
};

inline const char* levelToString(Level level) noexcept
{
    switch (level)
    {
        case Level::Debug:
            return "DEBUG";
        case Level::Info:
            return "INFO";
        case Level::Warning:
            return "WARNING";
        case Level::Error:
            return "ERROR";
    }
    return "UNKNOWN";
}

inline void log(Level level, std::string_view category, std::string_view message)
{
    std::fprintf(stderr, "[%s] [%.*s] %.*s\n",
                 levelToString(level),
                 static_cast<int>(category.size()), category.data() ? category.data() : "",
                 static_cast<int>(message.size()), message.data() ? message.data() : "");
}

inline void debug(std::string_view category, std::string_view message)
{
    log(Level::Debug, category, message);
}
inline void info(std::string_view category, std::string_view message)
{
    log(Level::Info, category, message);
}
inline void warn(std::string_view category, std::string_view message)
{
    log(Level::Warning, category, message);
}
inline void error(std::string_view category, std::string_view message)
{
    log(Level::Error, category, message);
}

} // namespace JunoLogger
