#include "owplog/c_api.h"

#include "owplog/owplog.h"

#include <iostream>
#include <mutex>
#include <string>
#include <vector>

namespace {

/** Mutex protecting fallback stdout/stderr writes. */
std::mutex g_fallback_mutex;

/**
 * @brief Convert C ABI integer level to owplog enum level.
 * @param level Numeric C ABI level.
 * @return Mapped owplog level enum.
 */
owplog::LogLevel as_level(const int level) {
    return owplog::parse_log_level(level);
}

/**
 * @brief Check whether an upstream owplog logger has sinks configured.
 * @return True when records can be forwarded to configured sinks.
 */
bool has_upstream_logger() {
    return owplog::has_handlers();
}

/**
 * @brief Write fallback output to stdout/stderr when no upstream logger exists.
 * @param level Record severity.
 * @param logger_name Logger name used for prefix.
 * @param message Message text.
 */
void fallback_emit(owplog::LogLevel level, const std::string& logger_name, const std::string& message) {
    std::lock_guard<std::mutex> lock(g_fallback_mutex);
    std::ostream& out = (static_cast<int>(level) >= static_cast<int>(owplog::LogLevel::Error)) ? std::cerr : std::cout;
    out << "[" << owplog::log_level_to_string(level) << "] "
        << "(" << logger_name << ") "
        << message << '\n';
    out.flush();
}

/**
 * @brief Submit to upstream logger or fallback output, depending on availability.
 * @param level Record severity.
 * @param logger_name Logger name.
 * @param message Message text.
 * @param source Optional source metadata.
 * @param rank Optional rank metadata.
 * @param language Optional caller language label.
 */
void submit_or_fallback(
    owplog::LogLevel level,
    const std::string& logger_name,
    const std::string& message,
    const owplog::utility::SourceLocation& source,
    int rank,
    const std::string& language
) {
    if (level == owplog::LogLevel::Off) {
        return;
    }

    if (has_upstream_logger()) {
        owplog::log(level, logger_name, message,  source, owplog::LogOrigin::CAbi, rank, language);
        return;
    }

    // Fallback path cannot persist full metadata, but still emits the message.
    fallback_emit(level, logger_name, message);
}

/**
 * @brief Convert optional C metadata to SourceLocation.
 * @param meta Optional metadata pointer.
 * @return SourceLocation extracted from metadata.
 */
owplog::utility::SourceLocation source_from_meta(const owplog_log_meta* meta) {
    owplog::utility::SourceLocation source{};
    if (meta == nullptr) {
        return source;
    }
    if (meta->file != nullptr) {
        source.file = meta->file;
    }
    source.line = meta->line;
    if (meta->function != nullptr) {
        source.function = meta->function;
    }
    return source;
}

/**
 * @brief Extract optional rank from metadata.
 * @param meta Optional metadata pointer.
 * @return Rank value or 0.
 */
int rank_from_meta(const owplog_log_meta* meta) {
    if (meta == nullptr) {
        return 0;
    }
    return meta->rank;
}

/**
 * @brief Extract optional language label from metadata.
 * @param meta Optional metadata pointer.
 * @return Language string or empty string.
 */
std::string language_from_meta(const owplog_log_meta* meta) {
    if (meta == nullptr || meta->language == nullptr) {
        return "";
    }
    return meta->language;
}

} // namespace

extern "C" {

/**
 * @brief Submit one C ABI record using explicit logger name.
 * @param level Numeric level from C API constants.
 * @param logger_name Nullable logger name; defaults to `owplog.c`.
 * @param message Nullable message text; defaults to empty string.
 * @post Record is routed to upstream logger when available, else stdio fallback.
 */
void owplog_logger_log(int level, const char* logger_name, const char* message) {
    owplog_logger_log_ex(level, logger_name, message, nullptr);
}

/**
 * @brief Submit one C ABI record with optional metadata.
 * @param level Numeric level from C API constants.
 * @param logger_name Nullable logger name.
 * @param message Nullable message text.
 * @param meta Nullable metadata pointer.
 * @post Optional metadata is forwarded on upstream logger path.
 */
void owplog_logger_log_ex(int level, const char* logger_name, const char* message, const owplog_log_meta* meta) {
    const std::string safe_logger_name = (logger_name != nullptr && *logger_name != '\0') ? logger_name : "owplog.c";
    const std::string safe_message = (message != nullptr) ? message : "";
    submit_or_fallback(
        as_level(level),
        safe_logger_name,
        safe_message,
        source_from_meta(meta),
        rank_from_meta(meta),
        language_from_meta(meta));
}

void owplog_logger_log_full(
    const int level,
    const char* logger_name,
    const char* message,
    const char* language,
    const char* filename,
    int line_number,
    const char* function_name,
    int rank
) {
    const std::string safe_logger_name = (logger_name != nullptr && *logger_name != '\0') ? logger_name : "owplog.c";
    const std::string safe_message = (message != nullptr) ? message : "";
    const owplog::utility::SourceLocation source{filename, line_number, function_name};
    submit_or_fallback(
        as_level(level),
        safe_logger_name,
        safe_message,
        source,
        rank,
        language
    );
}

} // extern "C"
