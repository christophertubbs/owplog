//
// Created by christopher.tubbs on 12/3/26.
//

#ifndef OWPLOG_ERRORS_H
#define OWPLOG_ERRORS_H
#include <stdexcept>
#include <chrono>
#include <concepts>
#include <source_location>
#include <thread>
#include <typeindex>
#include <sstream>

#include "owplog/utility.hpp"

namespace owplog::errors {
    [[nodiscard]]
    inline std::string get_thread_id() {
        std::ostringstream string_converter;
        string_converter << std::this_thread::get_id();
        return string_converter.str();
    }

    template<typename E = std::runtime_error>
        requires (std::derived_from<E, std::exception> && !std::is_final_v<E>)
    class WrappedError : public E {
        const utility::SourceLocation location_;
        const std::chrono::system_clock::time_point timestamp_ = std::chrono::system_clock::now();
        const std::string thread_id_ = get_thread_id();

        public:
            using exception_type_t = E;

            explicit WrappedError(
                std::string message,
                const std::source_location location = std::source_location::current()
            ) requires std::constructible_from<E, std::string>
                : E(std::move(message)),
                    location_(utility::SourceLocation::from_source_location(location)) {}

            explicit WrappedError(
                std::string message,
                const utility::SourceLocation& location
            ) requires std::constructible_from<E, std::string>
                : E(std::move(message)),
                    location_(location) {}

            explicit WrappedError(
                const std::source_location& location = std::source_location::current()
            ) requires std::default_initializable<E>
                : E(),
                    location_(utility::SourceLocation::from_source_location(location)) {}

            explicit WrappedError(
                const E& error,
                const std::source_location location = std::source_location::current()
            ) : E(error),
                    location_(utility::SourceLocation::from_source_location(location)) {}

            [[nodiscard]]
            std::string filename() const noexcept {
                return this->location_.file;
            }

            [[nodiscard]]
            std::string function_name() const {
                return this->location_.function;
            }

            [[nodiscard]]
            int line() const noexcept {
                return this->location_.line;
            }

            [[nodiscard]]
            std::string thread_id() const {
                return this->thread_id_;
            }

            [[nodiscard]]
            std::chrono::system_clock::time_point timestamp() const {
                return this->timestamp_;
            }
    };

    /**
     * Throw an error with a formatted error message
     *
     * @p error_type is passed as a string rather than a template so the type may be in the message
     *
     * @param error_type The name of the type of error to throw
     * @param error_message The core message to transmit
     * @param file The file where the error occurred
     * @param line The line in the file where the error occurred
     * @param function The name of the function where the error occurred
     * @param message_format The format to write the message in
     * @throws std::exception Throws the type of error defined if it is handled
     */
    [[noreturn]]
    inline void throw_error(
        const std::string& error_type,
        const std::string& error_message,
        const std::string& file,
        const int line,
        const std::string& function,
        const std::string& message_format = "%(message)s"
    ) {
        const std::string formatted_message = utility::format_message(
            message_format,
            {
                {"%(message)s", error_message},
                {"%(lineno)d", std::to_string(line)},
                {"%(filename)s", file},
                {"%(funcName)s", function},
                {"%(exc_info)s", error_type}
            }
        );

        const utility::SourceLocation location{
            .file = file,
            .line = line,
            .function = function
        };

        const std::string type_of_error = utility::lowercase(error_type);

        if (utility::is_one_of(type_of_error, "std::logic_error", "logic_error")) {
            throw WrappedError<std::logic_error>(formatted_message, location);
        }

        if (utility::is_one_of(type_of_error, "invalid_argument", "std::invalid_argument")) {
            throw WrappedError<std::invalid_argument>(formatted_message, location);
        }

        if (utility::is_one_of(type_of_error, "out_of_range", "std::out_of_range")) {
            throw WrappedError<std::out_of_range>(formatted_message, location);
        }
        if (utility::is_one_of(type_of_error, "std::domain_error", "domain_error")) {
            throw WrappedError<std::domain_error>(formatted_message, location);
        }
        if (utility::is_one_of(type_of_error, "std::length_error", "length_error")) {
            throw WrappedError<std::length_error>(formatted_message, location);
        }

        if (utility::is_one_of(type_of_error, "out_of_range", "std::out_of_range")) {
            throw WrappedError<std::out_of_range>(formatted_message, location);
        }

        if (utility::is_one_of(type_of_error, "overflow_error", "std::overflow_error")) {
            throw WrappedError<std::overflow_error>(formatted_message, location);
        }

        if (utility::is_one_of(type_of_error, "underflow_error", "std::underflow_error")) {
            throw WrappedError<std::underflow_error>(formatted_message, location);
        }

        throw WrappedError(formatted_message, location);
    }

    [[noreturn]]
    inline void throw_error(
        const std::string_view error_type,
        const std::string_view error_message,
        const std::string_view message_format = "%(message)s",
        const std::source_location& location = std::source_location::current()
    ) {
        throw_error(
            std::string(error_type),
            std::string(error_message),
            location.file_name(),
            location.line(),
            location.function_name(),
            std::string(message_format)
        );
    }
}
#define DEFAULT_ERROR_FORMAT "%(filename)s %(funcName)s#%(lineno)d %(exc_info)s: %(message)s"
#define THROW_RUNTIME_ERROR(message) owplog::errors::throw_error("runtime_error", message, DEFAULT_ERROR_FORMAT)
#define LOGIC_ERROR(message, fmt) owplog::errors::throw_error("logic_error", message, fmt)
#define THROW_LOGIC_ERROR(message) owplog::errors::throw_error("logic_error", message, DEFAULT_ERROR_FORMAT)
#define INVALID_ARGUMENT(message, fmt) owplog::errors::throw_error("invalid_argument", message, fmt)
#define THROW_INVALID_ARGUMENT(message) owplog::errors::throw_error("invalid_argument", message, DEFAULT_ERROR_FORMAT)
#define OUT_OF_RANGE(message, fmt) owplog::errors::throw_error("out_of_range", message, fmt)
#define THROW_OUT_OF_RANGE(message) owplog::errors::throw_error("out_of_range", message, DEFAULT_ERROR_FORMAT)
#define DOMAIN_ERROR(message, fmt) owplog::errors::throw_error("domain_error", message, fmt)
#define THROW_DOMAIN_ERROR(message) owplog::errors::throw_error("domain_error", message, DEFAULT_ERROR_FORMAT)
#define LENGTH_ERROR(message, fmt) owplog::errors::throw_error("length_error", message, fmt)
#define THROW_LENGTH_ERROR(message) owplog::errors::throw_error("length_error", message, DEFAULT_ERROR_FORMAT)
#define OVERFLOW_ERROR(message, fmt) owplog::errors::throw_error("overflow_error", message, fmt)
#define THROW_OVERFLOW_ERROR(message) owplog::errors::throw_error("overflow_error", message, DEFAULT_ERROR_FORMAT)
#define UNDERFLOW_ERROR(message, fmt) owplog::errors::throw_error("underflow_error", message, fmt)
#define THROW_UNDERFLOW_ERROR(message) owplog::errors::throw_error("underflow_error", message, DEFAULT_ERROR_FORMAT)
#endif //OWPLOG_ERRORS_H
