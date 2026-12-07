//
// Created by christopher.tubbs on 5/28/26.
//
#include "owplog/handlers/console_handler.h"
#include "owplog/utility.hpp"

namespace owplog::handlers {
    /**
     * @brief Construct console handler behavior.
     * @param stderr_for_errors Route ERROR+ records to stderr.
     * @param suppress_captured_streams Skip output for captured stdio records.
     */
    ConsoleHandler::ConsoleHandler(
        const std::string& name,
        bool stderr_for_errors,
        bool suppress_captured_streams
    ) : stderr_for_errors_(stderr_for_errors), suppress_captured_streams_(suppress_captured_streams) {
        this->name_ = name;
    }

    ConsoleHandler::ConsoleHandler(const configuration::HandlerConfiguration &configuration) {
        this->stderr_for_errors_ = configuration.extra.get<bool>("stderr_for_errors", true);
        this->suppress_captured_streams_ = configuration.extra.get<bool>("suppress_captured_streams", true);
        this->apply_configuration(configuration);
    }

    /**
     * @brief Write formatted record to stdout/stderr.
     * @param record Original record metadata.
     * @param pre_formatted_message A message that has already been formatted by the emitter
     */
    void ConsoleHandler::handle_record(const LogRecord& record, const std::string& pre_formatted_message) {
        bool origin_is_captured_stream = record.origin == LogOrigin::CapturedStderr;
        origin_is_captured_stream |= record.origin == LogOrigin::CapturedStdout;
        if (this->suppress_captured_streams_ && origin_is_captured_stream) {
            return;
        }

        std::string formatted_message;

        if (pre_formatted_message.empty()) {
            formatted_message = this->formatter_->format(record);
        } else {
            formatted_message = pre_formatted_message;
        }

        if (formatted_message.empty()) {
            throw std::invalid_argument(
                "Cannot handle a message within " +
                get_class_name() + " " + this->name() +
                " - the formatter (" +
                this->formatter_->to_string() +
                ") generated an empty message."
            );
        }

        std::lock_guard lock(io_mutex_);

        const bool is_high_severity = static_cast<int>(record.level) >= static_cast<int>(LogLevel::Error);

        int target_descriptor;
        // Select stderr for high-severity output when configured.
        if (this->stderr_for_errors_ && is_high_severity) {
            target_descriptor = this->stderr_descriptor_;
        } else {
            target_descriptor = this->stdout_descriptor_;
        }

        const char* next_byte = pre_formatted_message.data();
        std::size_t remaining_byte_count = pre_formatted_message.size();

        while (remaining_byte_count > 0U) {
            const ssize_t written_byte_count = ::write(
                target_descriptor,
                next_byte,
                remaining_byte_count
            );

            if (written_byte_count < 0)
            {
                if (errno == EINTR)
                {
                    continue;
                }
                throw std::runtime_error("Unable to write to console: " + std::to_string(written_byte_count));
            }

            next_byte += written_byte_count;
            remaining_byte_count -= static_cast<std::size_t>(written_byte_count);
        }

        const ssize_t characters_written = ::write(target_descriptor, "\n", 1);

        if (characters_written != 1) {
            throw std::runtime_error("Unable to write newline to console");
        }
    }

    void ConsoleHandler::set_stderr_descriptor(const int descriptor) {
        this->stderr_descriptor_ = descriptor;
    }

    void ConsoleHandler::set_stdout_descriptor(const int descriptor) {
        this->stdout_descriptor_ = descriptor;
    }

    std::string ConsoleHandler::to_string() const noexcept {
        std::string representation = get_class_name() + ": Name='" +
            this->name() +
            "', Direct errors and critical messages to ";

        if (this->stderr_for_errors_) {
            representation += "stderr";
        } else {
            representation += "stdout";
        }

        if (this->suppress_captured_streams_) {
            representation += " and prevent the original messages from re-entering stdout and stderr";
        } else {
            representation += " and allow original messages to enter stdout and stderr with formatted messages";
        }

        return representation;
    }
}
