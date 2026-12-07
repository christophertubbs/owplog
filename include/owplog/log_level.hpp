#ifndef OWPLOG_LOG_LEVEL_HPP
#define OWPLOG_LOG_LEVEL_HPP

/**
 * @file log_level.hpp
 * @brief Log level definitions and conversion helpers.
 */

#include <string_view>

#include "owplog/utility.hpp"
#include "owplog/errors.h"

namespace owplog {

    /**
     * @brief Canonical log levels used throughout owplog.
     */
    enum class LogLevel : std::uint8_t {
        /** Trace-level diagnostic output. */
        Trace = 0,
        /** Debug-level output. */
        Debug = 10,
        /** Informational output. */
        Info = 20,
        /** Warning output. */
        Warning = 30,
        /** Error output. */
        Error = 40,
        /** Critical output. */
        Critical = 50,
        /** Logging disabled. */
        Off = 60
    };

    /**
     * @brief Convert a log level enum to a display string.
     * @param level Input level.
     * @return Uppercase textual level label.
     * @pre `level` should be a known enumerator.
     * @post Returns a stable string literal with static storage duration.
     * @throws No exceptions.
     */
    inline std::string log_level_to_string(const LogLevel level) {
        switch (level) {
            case LogLevel::Trace: return "TRACE";
            case LogLevel::Debug: return "DEBUG";
            case LogLevel::Info: return "INFO";
            case LogLevel::Warning: return "WARNING";
            case LogLevel::Error: return "ERROR";
            case LogLevel::Critical: return "CRITICAL";
            case LogLevel::Off: return "OFF";
            default: return "UNKNOWN";
        }
    }

    /**
     * @brief Map an integer value to the nearest owplog log level threshold.
     * @param value Numeric level.
     * @return Mapped @ref LogLevel value.
     * @pre None.
     * @post Always returns a valid @ref LogLevel enumerator.
     * @throws No exceptions.
     */
    inline LogLevel parse_log_level(const int value) {
        if (value <= static_cast<int>(LogLevel::Trace)) return LogLevel::Trace;
        if (value <= static_cast<int>(LogLevel::Debug)) return LogLevel::Debug;
        if (value <= static_cast<int>(LogLevel::Info)) return LogLevel::Info;
        if (value <= static_cast<int>(LogLevel::Warning)) return LogLevel::Warning;
        if (value <= static_cast<int>(LogLevel::Error)) return LogLevel::Error;
        if (value <= static_cast<int>(LogLevel::Critical)) return LogLevel::Critical;
        return LogLevel::Off;
    }

    /**
     * @brief Get a valid log level from a string-like, case-insensitive
     * @param value The string-like to interpret as a LogLevel
     * @return Mapped @ref LogLevel value
     * @pre None
     * @throws Exception if the value is not the valid name for a LogLevel
     */
    inline LogLevel parse_log_level(const std::string_view& value) {
        std::string level = utility::lowercase(value);
        level = utility::strip(level);

        if (level == "notset" || level == "trace") {
            return LogLevel::Trace;
        }
        if (level == "debug") {
            return LogLevel::Debug;
        }
        if (level == "info") {
            return LogLevel::Info;
        }
        if (level == "warning" || level == "warn") {
            return LogLevel::Warning;
        }
        if (level == "error") {
            return LogLevel::Error;
        }
        if (level == "critical" || level == "fatal") {
            return LogLevel::Critical;
        }
        if (level == "off") {
            return LogLevel::Off;
        }

        THROW_INVALID_ARGUMENT("Cannot interpret '" + std::string(value) + "' as a LogLevel");
    };

} // namespace owplog

#endif
