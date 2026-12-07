//
// Created by christopher.tubbs on 11/12/26.
//

#ifndef OWPLOG_LOG_BUS_H
#define OWPLOG_LOG_BUS_H
#include <atomic>
#include <memory>
#include <mutex>

#include "owplog/configuration/configuration.h"
#include "owplog/handlers/log_handler.h"
#include "owplog/filters/log_filter.h"
#include "owplog/formatters/log_formatter.h"
#include "owplog/core/logger.h"
#include "owplog/utility.hpp"
#include "owplog/log_record.hpp"
#include "owplog/system_io/capture.h"

namespace owplog::core {
    class LogBus final {
        const std::string root_alias_ = "";
        std::unordered_map<std::string, handlers::LogHandlerPtr> handlers_{};
        std::unordered_map<std::string, filters::LogFilterPtr> filters_{};
        std::unordered_map<std::string, formatters::LogFormatterPtr> formatters_{};
        std::unordered_map<std::string, LoggerPtr> loggers_{};
        LoggerPtr root_ = nullptr;

        /** Pending queue consumed by worker thread. */
        utility::TrackedDispatchQueue<LogRecord> queue_{};
        /** Dedicated asynchronous worker thread. */
        std::thread worker_{};
        /** The maximum number of bytes that may be written prior flushing */
        uint32_t maximum_buffer_size_ = 1024 * 1024;
        /** True when a worker thread is running. */
        std::atomic<bool> running_ = false;
        /** Shutdown request flag observed by worker loop. */
        std::atomic<bool> stop_requested_ = false;
        std::atomic<bool> is_configured_ = false;
        bool capture_stdout_ = true;
        bool capture_stderr_ = true;

        /** Mutex protecting configuration state (level/filters/handlers/formatter). */
        mutable std::recursive_mutex state_mutex_{};

        public:
            static LogBus& instance(const configuration::LoggingDictConfiguration* configuration = nullptr) {
                static LogBus singleton{};
                if (configuration != nullptr) {
                    singleton.configure(*configuration);
                }
                return singleton;
            }
            LogBus() {
                this->shared_dispatch_callback_ = std::make_shared<DispatchCallback>(
                    [this](LogRecord record) -> void {
                        this->enqueue(std::move(record));
                    }
                );
            };
            explicit LogBus(const configuration::LoggingDictConfiguration& configuration);
            ~LogBus();

            void configure(const configuration::LoggingDictConfiguration& configuration) {
                this->configure_internal(configuration);
                this->internal_start();
            }

            SharedDispatchCallback get_dispatch_callback();

            /**
             * @brief Stop worker thread and optional stdio capture.
             * @pre None.
             * @post Worker thread is stopped and stdio capture is inactive.
             * @note Safe to call multiple times.
             */
            void shutdown();

            /**
             * @brief Check whether stdio capture is active.
             * @return True when capture helper is active.
             * @pre None.
             * @post Logger state is unchanged.
             * @throws No intentional exceptions.
             */
            bool stdio_capture_active() const;

            /**
             * @brief Check whether the logger currently has configured sinks.
             * @return True when at least one handler is configured.
             * @pre None.
             * @post Logger state is unchanged.
             * @throws No intentional exceptions.
             */
            bool has_handlers() const;

            /**
             * @return Whether the bus has been configured
             */
            bool is_configured() const;

            LoggerPtr root_logger();

            /**
             * @brief Push record into a queue and notify a worker.
             * @param record Record to enqueue.
             */
            void enqueue(LogRecord record);

            /** Forward declaration for internal stdio capture bridge. */
            class StdioCapture;

            /**
             * @brief Add a sink destination.
             * @param handler Handler instance to append.
             * @pre `sink` should be non-null for useful output.
             * @post Handler list contains appended sink pointer.
             * @throws May propagate allocation failures when growing sink storage.
             */
            void add_handler(const handlers::LogHandlerPtr& handler);

            /**
             * @brief Remove all configured sinks.
             * @pre None.
             * @post Handler list is empty.
             * @throws No intentional exceptions.
             */
            void clear_handlers();

            /**
             * @brief Add a process-level filter.
             * @param filter Filter to append.
             * @pre `filter` should be non-null for useful filtering.
             * @post Filter list contains appended filter pointer.
             * @throws May propagate allocation failures when growing filter storage.
             */
            void add_filter(const filters::LogFilterPtr& filter);

            /**
             * @brief Remove all process-level filters.
             * @pre None.
             * @post Process-level filter list is empty.
             * @throws No intentional exceptions.
             */
            void clear_filters();

            /**
             * @brief Replace active formatter.
             * @param formatter Formatter instance (null restores default pattern formatter).
             * @pre None.
             * @post Formatter used by subsequent records is updated.
             * @throws May propagate allocation failures when restoring default formatter.
             */
            void add_formatter(const formatters::LogFormatterPtr& formatter);

            /**
             * @brief Enqueue one log record for a specific logger.
             * @param level Severity level.
             * @param message Message text.
             * @param logger_name Logical logger name.
             * @param source Optional source location.
             * @param origin Record origin category.
             * @param rank Optional HPC rank (-1 when unknown).
             * @param language Optional caller language/runtime label.
             * @pre `level` should not be @ref LogLevel::Off to produce output.
             * @post Accepted records are queued for asynchronous processing.
             * @post Rejected records (threshold/off) leave queue unchanged.
             * @throws May propagate allocation failures while creating queue records.
             */
            void log(
                LogLevel level,
                const std::string_view& logger_name,
                const std::string_view& message,
                const utility::SourceLocation& source = {},
                LogOrigin origin = LogOrigin::Application,
                int rank = 0,
                const std::string_view& language = "C++"
            );

            /**
             * @brief Enqueue one log record for all appropriate loggers.
             * @param level Severity level.
             * @param message Message text.
             * @param source Optional source location.
             * @param origin Record origin category.
             * @param rank Optional HPC rank (-1 when unknown).
             * @param language Optional caller language/runtime label.
             * @pre `level` should not be @ref LogLevel::Off to produce output.
             * @post Accepted records are queued for asynchronous processing.
             * @post Rejected records (threshold/off) leave queue unchanged.
             * @throws May propagate allocation failures while creating queue records.
             */
            void log(
                const LogLevel level,
                const std::string_view& message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = 0,
                const std::string_view& language = "C++"
            ) {
                this->log(
                    level,
                    this->root_alias_,
                    message,
                    source,
                    origin,
                    rank,
                    language
                );
            }

            void error(
                const std::string_view& logger_name,
                const std::string_view& message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = 0,
                const std::string_view& language = "C++"
            ) {
                this->log(
                    LogLevel::Error,
                    logger_name,
                    message,
                    source,
                    origin,
                    rank,
                    language
                );
            }

            void error(
                const std::string_view message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = 0,
                const std::string_view language = "C++"
            ) {
                this->log(
                    LogLevel::Error,
                    message,
                    source,
                    origin,
                    rank,
                    language
                );
            }

            void error(
                const std::string_view logger_name,
                const std::exception& message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = 0,
                const std::string_view language = "C++"
            ) {
                this->log(
                    LogLevel::Error,
                    logger_name,
                    message.what(),
                    source,
                    origin,
                    rank,
                    language
                );
            }

            void error(
                const std::exception& message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = 0,
                const std::string_view language = "C++"
            ) {
                this->log(
                    LogLevel::Error,
                    message.what(),
                    source,
                    origin,
                    rank,
                    language
                );
            }

            void warning(
                const std::string_view logger_name,
                const std::string_view message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = 0,
                const std::string_view language = "C++"
            ) {
                this->log(
                    LogLevel::Warning,
                    logger_name,
                    message,
                    source,
                    origin,
                    rank,
                    language
                );
            }

            void warning(
                const std::string_view message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = 0,
                const std::string_view language = "C++"
            ) {
                this->log(
                    LogLevel::Warning,
                    message,
                    source,
                    origin,
                    rank,
                    language
                );
            }

            void info(
                const std::string_view logger_name,
                const std::string_view message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = 0,
                const std::string_view language = "C++"
            ) {
                this->log(
                    LogLevel::Info,
                    logger_name,
                    message,
                    source,
                    origin,
                    rank,
                    language
                );
            }

            void info(
                const std::string_view message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = 0,
                const std::string_view language = "C++"
            ) {
                this->log(
                    LogLevel::Info,
                    message,
                    source,
                    origin,
                    rank,
                    language
                );
            }

            void debug(
                const std::string_view logger_name,
                const std::string_view message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = 0,
                const std::string_view language = "C++"
            ) {
                this->log(
                    LogLevel::Debug,
                    logger_name,
                    message,
                    source,
                    origin,
                    rank,
                    language
                );
            }

            void debug(
                const std::string_view message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = 0,
                const std::string_view language = "C++"
            ) {
                this->log(
                    LogLevel::Debug,
                    message,
                    source,
                    origin,
                    rank,
                    language
                );
            }

            void critical(
                const std::string_view logger_name,
                const std::string_view message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = 0,
                const std::string_view language = "C++"
            ) {
                this->log(
                    LogLevel::Critical,
                    logger_name,
                    message,
                    source,
                    origin,
                    rank,
                    language
                );
            }

            void critical(
                const std::string_view& message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = 0,
                const std::string_view language = "C++"
            ) {
                this->log(
                    LogLevel::Critical,
                    message,
                    source,
                    origin,
                    rank,
                    language
                );
            }

            void flush() const;

            LoggerPtr getLogger(const std::string& name);
        private:
            /**
             * Generate a copy of the root logger
             * @param name A non-empty name for the new logger based off of the root logger
             * @return A Logger based off of the root logger
             */
            LoggerPtr clone_root(const std::string& name);

            /**
             * @brief Start capturing process stdout/stderr streams.
             * @return True on success.
             * @pre At least one of `capture_stdout` or `capture_stderr` must be true.
             * @post On success, selected streams are redirected and capture threads are active.
             * @post On failure, capture is not active for newly requested streams.
             * @throws May propagate allocation failures when creating capture infrastructure.
             */
            bool capture_stdio();

            /**
             * @brief Stop stream capture threads and restore descriptors.
             * @pre None.
             * @post Capture is inactive and descriptors are restored for streams that were captured.
             * @note Safe to call multiple times.
             */
            void stop_stdio_capture() const;
            void internal_shutdown();
            void internal_start();
            void configure_internal(const configuration::LoggingDictConfiguration& configuration);

            /** @brief Worker thread main loop. */
            void worker_loop();

            /** Optional stdio capture subsystem instance. */
            std::unique_ptr<StdioCapture> stdio_capture_ = nullptr;

            handlers::LogHandlerPtr create_handler(
                const configuration::HandlerConfiguration& configuration
            ) const;

            LoggerPtr create_logger(const configuration::LoggerConfiguration& configuration);

            SharedDispatchCallback shared_dispatch_callback_;
    };

    class LogBus::StdioCapture : public system_io::LogIOCapture<LogBus> {
    public:
        /** @brief Construct logger stdio capture bridge. */
        explicit StdioCapture(LogBus& bus) : LogIOCapture(bus) {}
    };

}
#endif //OWPLOG_LOG_BUS_H
