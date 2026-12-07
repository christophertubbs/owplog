//
// Created by christopher.tubbs on 5/28/26.
//

#ifndef OWPLOG_OWPLOG_H
#define OWPLOG_OWPLOG_H
#include <filesystem>
#include <iostream>
#include "owplog/formatters/formatters.h"
#include "owplog/filters/filters.h"
#include "log_level.hpp"
#include <map>
#include "owplog/core/core.h"
#include "owplog/handlers/handlers.h"
#include "owplog/configuration/json_parser.h"

namespace owplog {
    using core::Logger;
    using core::LoggerPtr;
    using formatters::LogFormatterPtr;
    using formatters::formatter_registry;
    using filters::LogFilter;
    using owplog::LogLevel;
    using handlers::LogHandlerPtr;

    inline void configure(const configuration::LoggingDictConfiguration& configuration) {
        core::LogBus::instance().configure(configuration);
    }

    inline LoggerPtr getLogger(const std::string& name = "") {
        return core::LogBus::instance().getLogger(name);
    }

    /**
     * Launch the logger with very basic file logging
     *
     * @param filename Where to write the logs to
     * @param format The message format for the logs
     * @param datefmt The date format for the logs
     */
    inline void basicConfig(
        const std::string& filename,
        const std::string& format = configuration::DEFAULT_MESSAGE_FORMAT,
        const std::string& datefmt = configuration::DEFAULT_DATE_FORMAT
    ) {
        configuration::HandlerConfiguration file_handler_configuration{
            .name = configuration::DEFAULT_HANDLER_NAME,
            .class_name = "FileHandler"
        };
        file_handler_configuration.extra.set("filename", filename);

        configuration::FormatterConfiguration formatter_configuration{
            .name = configuration::DEFAULT_FORMATTER_NAME,
            .format = format,
            .date_format = datefmt
        };
        const configuration::LoggingDictConfiguration args{
            .formatters = {
                {formatter_configuration.name, formatter_configuration}
            },
            .handlers = {
                {file_handler_configuration.name, file_handler_configuration}
            },
            .root = {
                .handlers = {file_handler_configuration.name}
            }
        };
        configure(args);
    }

    /**
     * Start the logging framework with the most basic settings
     */
    inline void basicConfig() {
        configure({
            .formatters = {
                {formatters::default_formatter_configuration().name, formatters::default_formatter_configuration()}
            },
            .handlers = {
                {
                    handlers::default_handler_configuration().name, handlers::default_handler_configuration()
                }},
            .root = {
                .handlers = {handlers::default_handler_configuration().name}
            }
        });
    }

    inline void configureFromJSON(const std::filesystem::path& path) {
        configuration::JsonParserResult parsing_result;
        const configuration::LoggingDictConfiguration configuration = configuration::parse_logging_dict_config_json_file(
            path,
            parsing_result
        );
        for (const configuration::JsonParserMessage& warning : parsing_result.warnings) {
            std::cerr << "WARNING at '" << warning.path << "': " << warning.message << std::endl;
        }

        if (not parsing_result.ok()) {
            std::vector<std::string> messages;
            messages.reserve(parsing_result.errors.size());

            std::ranges::transform(
                parsing_result.errors,
                std::back_inserter(messages),
                [](const configuration::JsonParserMessage& error) -> std::string {
                    return "    - '" + error.path + "': " + error.message;
                }
            );

            std::string error_message = "\nError: Could not read logging configuration at: '" + path.string() + "'\n";
            error_message += utility::join_strings(messages, "\n");

            THROW_INVALID_ARGUMENT(error_message);
        }

        configure(configuration);
    }

    inline void configureFromJSON(const std::string& path) {
        const std::filesystem::path real_path{path};
        configureFromJSON(real_path);
    }

    inline void shutdown() {
        core::LogBus::instance().shutdown();
    }
    void add_formatter(formatters::LogFormatterPtr& formatter);
    void add_handler(handlers::LogHandlerPtr& handler);
    void add_filter(filters::LogFilterPtr& filter);

    inline bool has_handlers() {
        return core::LogBus::instance().has_handlers();
    }

    inline bool is_configured() {
        return core::LogBus::instance().is_configured();
    }

    inline void log(
        const LogLevel level,
        const std::string_view logger_name,
        const std::string_view message,
        const utility::SourceLocation& source = {},
        const LogOrigin origin = LogOrigin::Application,
        const int rank = 0,
        const std::string_view language = "C++"
    ) {
        core::LogBus::instance().log(
            level,
            logger_name,
            message,
            source,
            origin,
            rank,
            language
        );
    }

    inline void log(
        const LogLevel level,
        const std::string_view message,
        const utility::SourceLocation& source = {},
        const LogOrigin origin = LogOrigin::Application,
        const int rank = 0,
        const std::string_view language = "C++"
    ) {
        core::LogBus::instance().log(
            level,
            message,
            source,
            origin,
            rank,
            language
        );
    }

    inline void error(
        const std::string_view logger_name,
        const std::string_view message,
        const utility::SourceLocation& source = {},
        const LogOrigin origin = LogOrigin::Application,
        const int rank = 0,
        const std::string_view language = "C++"
    ) {
        core::LogBus::instance().error(
            logger_name,
            message,
            source,
            origin,
            rank,
            language
        );
    }

    inline void error(
        const std::string_view logger_name,
        const std::exception& exception,
        const utility::SourceLocation& source = {},
        const LogOrigin origin = LogOrigin::Application,
        const int rank = 0,
        const std::string_view language = "C++"
    ) {
        core::LogBus::instance().error(
            logger_name,
            exception,
            source,
            origin,
            rank,
            language
        );
    }

    inline void error(
        const std::exception& message,
        const utility::SourceLocation& source = {},
        const LogOrigin origin = LogOrigin::Application,
        const int rank = 0,
        const std::string_view language = "C++"
    ) {
        core::LogBus::instance().error(
            message,
            source,
            origin,
            rank,
            language
        );
    }

    inline void warning(
        const std::string_view logger_name,
        const std::string_view message,
        const utility::SourceLocation& source = {},
        const LogOrigin origin = LogOrigin::Application,
        const int rank = 0,
        const std::string_view language = "C++"
    ) {
        core::LogBus::instance().warning(
            logger_name,
            message,
            source,
            origin,
            rank,
            language
        );
    }

    inline void warning(
        const std::string_view message,
        const utility::SourceLocation& source = {},
        const LogOrigin origin = LogOrigin::Application,
        const int rank = 0,
        const std::string_view language = "C++"
    ) {
        core::LogBus::instance().warning(
            message,
            source,
            origin,
            rank,
            language
        );
    }

    inline void info(
        const std::string_view logger_name,
        const std::string_view message,
        const utility::SourceLocation& source = {},
        const LogOrigin origin = LogOrigin::Application,
        const int rank = 0,
        const std::string_view language = "C++"
    ) {
        core::LogBus::instance().info(
            logger_name,
            message,
            source,
            origin,
            rank,
            language
        );
    }

    inline void info(
        const std::string_view message,
        const utility::SourceLocation& source = {},
        const LogOrigin origin = LogOrigin::Application,
        const int rank = 0,
        const std::string_view language = "C++"
    ) {
        core::LogBus::instance().info(
            message,
            source,
            origin,
            rank,
            language
        );
    }

    inline void debug(
        const std::string_view logger_name,
        const std::string_view message,
        const utility::SourceLocation& source = {},
        const LogOrigin origin = LogOrigin::Application,
        const int rank = 0,
        const std::string_view language = "C++"
    ) {
        core::LogBus::instance().debug(
            logger_name,
            message,
            source,
            origin,
            rank,
            language
        );
    }

    inline void debug(
        const std::string_view message,
        const utility::SourceLocation& source = {},
        const LogOrigin origin = LogOrigin::Application,
        const int rank = 0,
        const std::string_view language = "C++"
    ) {
        core::LogBus::instance().debug(
            message,
            source,
            origin,
            rank,
            language
        );
    }

    inline void critical(
        const std::string_view logger_name,
        const std::string_view message,
        const utility::SourceLocation& source = {},
        const LogOrigin origin = LogOrigin::Application,
        const int rank = 0,
        const std::string_view language = "C++"
    ) {
        core::LogBus::instance().critical(
            logger_name,
            message,
            source,
            origin,
            rank,
            language
        );
    }

    inline void critical(
        const std::string_view message,
        const utility::SourceLocation& source = {},
        const LogOrigin origin = LogOrigin::Application,
        const int rank = 0,
        const std::string_view language = "C++"
    ) {
        core::LogBus::instance().critical(
            message,
            source,
            origin,
            rank,
            language
        );
    }

    inline void flush() {
        core::LogBus::instance().flush();
    }
}

/** Source location helper macro for call-site metadata injection. */
#define OWPLOG_SOURCE_LOCATION ::owplog::utility::SourceLocation{__FILE__, __LINE__, __func__}

/** Convenience macro for full custom log call with explicit level/name/message. */
#define OWPLOG_LOG(level, logger_name, message) \
::owplog::log((level), (logger_name), (message), OWPLOG_SOURCE_LOCATION)

/** Convenience macro for INFO-level messages on default logger name. */
#define OWPLOG_LOG_INFO_MSG(message) \
::owplog::info("", (message), OWPLOG_SOURCE_LOCATION)

/** Convenience macro for WARNING-level messages on default logger name. */
#define OWPLOG_LOG_WARNING_MSG(message) \
::owplog::warning("", (message), OWPLOG_SOURCE_LOCATION)

/** Convenience macro for ERROR-level messages on default logger name. */
#define OWPLOG_LOG_ERROR_MSG(message) \
::owplog::error("", (message), OWPLOG_SOURCE_LOCATION)
#endif //OWPLOG_OWPLOG_H
