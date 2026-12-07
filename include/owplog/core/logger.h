//
// Created by christopher.tubbs on 6/1/26.
//

#ifndef OWPLOG_LOGGER_H
#define OWPLOG_LOGGER_H

#include <string>

#include "owplog/log_level.hpp"
#include "owplog/handlers/handlers.h"
#include "owplog/log_record.hpp"
#include "owplog/formatters/formatters.h"

namespace owplog::core {
    using DispatchCallback = std::function<void(LogRecord)>;
    using SharedDispatchCallback = std::shared_ptr<DispatchCallback>;
    using WeakDispatchCallback = std::weak_ptr<DispatchCallback>;

    /**
     * @brief Process-wide asynchronous logger singleton.
     *
     * Producers enqueue @ref LogRecord objects and return quickly.
     * A dedicated worker thread dequeues records, applies filters/formatter,
     * and dispatches output to configured sinks.
     *
     * @pre None. The singleton is lazy-initialized on first access.
     * @post Logger lifetime spans the process.
     * @note Most methods are thread-safe unless otherwise documented.
     * @note API methods do not intentionally throw for normal operation.
     *       Allocation failures (for example `std::bad_alloc`) can still propagate.
     */
    class Logger final {
        public:
            Logger() = default;
            ~Logger() = default;
            Logger(const Logger& other) {
                std::lock_guard lock(other.state_mutex_);

                this->dispatcher_ = other.dispatcher_;
                this->level_ = other.level_;
                this->name_ = other.name_;
                this->handlers_ = other.handlers_;
                this->filters_ = other.filters_;
                this->propagate_ = other.propagate_;
                this->disabled_ = other.disabled_;
            }

            Logger& operator=(const Logger& other) {
                if (this == &other) {
                    return *this;
                }

                std::scoped_lock lock(
                    this->state_mutex_,
                    other.state_mutex_
                );

                this->dispatcher_ = other.dispatcher_;
                this->level_ = other.level_;
                this->name_ = other.name_;
                this->handlers_ = other.handlers_;
                this->filters_ = other.filters_;
                this->propagate_ = other.propagate_;
                this->disabled_ = other.disabled_;
                return *this;
            }

            /**
             * @brief Set process-level minimum accepted level.
             * @param level Minimum severity threshold.
             * @pre `level` is a valid @ref LogLevel value.
             * @post Future records below `level` are dropped before queueing.
             * @throws No intentional exceptions.
             */
            void set_level(LogLevel level) noexcept;

            /**
             * @brief Read current process-level threshold.
             * @return Configured level threshold.
             * @pre None.
             * @post Logger state is unchanged.
             * @throws No intentional exceptions.
             */
            LogLevel level() const noexcept;

            /**
             * @brief Add a sink destination.
            * @param handler Handler instance to append.
             * @pre `handler` should be non-null for useful output
             * @post Handler container contains the handler pointer
             */
            void add_handler(const handlers::LogHandlerPtr& handler) noexcept;

            /**
             * @brief Add a sink destination with the given key
             * @param handler_name The name of the handler to use instead of the handler's name
             * @param handler The pointer to the handler for messages
             * @pre `handler` should be non-null for useful output
             * @post Handler container contains the handler pointer
             */
            void add_handler(const std::string& handler_name, const handlers::LogHandlerPtr& handler) noexcept;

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
             */
            void add_filter(const filters::LogFilterPtr& filter) noexcept;

            void add_filter(const std::string& filter_name, const filters::LogFilterPtr& filter) noexcept;

            /**
             * @brief Remove all process-level filters.
             * @pre None.
             * @post Process-level filter list is empty.
             * @throws No intentional exceptions.
             */
            void clear_filters();

            /**
             * @brief Check whether the logger currently has configured sinks.
             * @return True when at least one handler is configured.
             * @pre None.
             * @post Logger state is unchanged.
             * @throws No intentional exceptions.
             */
            bool has_handlers() const noexcept;

            bool is_configured() const noexcept;

            /**
             * @brief Enqueue one log record.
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
                LogLevel level,
                const std::string_view& message,
                const utility::SourceLocation& source = {},
                LogOrigin origin = LogOrigin::Application,
                int rank = -1,
                const std::string_view& language = "C++"
            );

            void error(
                const std::string_view message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = -1,
                const std::string_view language = "C++"
            ) {
                this->log(LogLevel::Error, message, source, origin, rank, language);
            }

            void warning(
                const std::string_view message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = -1,
                const std::string_view language = "C++"
            ) {
                this->log(LogLevel::Warning, message, source, origin, rank, language);
            }

            void info(
                const std::string_view message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = -1,
                const std::string_view language = "C++"
            ) {
                this->log(LogLevel::Info, message, source, origin, rank, language);
            }

            void debug(
                const std::string_view message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = -1,
                const std::string_view language = "C++"
            ) {
                this->log(LogLevel::Debug, message, source, origin, rank, language);
            }

            void critical(
                const std::string_view message,
                const utility::SourceLocation& source = {},
                const LogOrigin origin = LogOrigin::Application,
                const int rank = -1,
                const std::string_view language = "C++"
            ) {
                this->log(LogLevel::Critical, message, source, origin, rank, language);
            }

            /**
             * @brief Wait until queue drains and flush all sinks.
             * @pre None.
             * @post All records accepted before call completion are dispatched.
             * @post Each configured handler has had `flush()` invoked once.
             * @throws No intentional exceptions.
             */
            void flush() const;

            void set_dispatcher(const SharedDispatchCallback& dispatch_function);

            [[nodiscard]]
            bool should_propagate() const noexcept {
                return this->propagate_;
            }

            void should_propagate(const bool propagate) noexcept {
                this->propagate_ = propagate;
            }

            [[nodiscard]]
            bool disabled() const noexcept {
                return this->disabled_;
            }

            void disabled(const bool logger_disabled) noexcept{
                this->disabled_ = logger_disabled;
            }

            [[nodiscard]]
            const std::string& name() const noexcept {
                return this->name_;
            }

            void name(const std::string& name) noexcept {
                this->name_ = name;
            }

            void process_record(const LogRecord& record) const;

            [[nodiscard]]
            std::string to_string() const noexcept;
        private:
            /**
             * @brief Evaluate process-level filters.
             * @param record Record under evaluation.
             * @return True when allowed by all filters.
             */
            bool passes_filters(const LogRecord& record) const;

            bool message_level_is_valid(const LogLevel& level) const;

            WeakDispatchCallback dispatcher_;

            /** Mutex protecting configuration state (level/filters/handlers/formatter). */
            mutable std::recursive_mutex state_mutex_;
            /** Global minimum severity threshold. */
            LogLevel level_ = LogLevel::Info;
            /** Active handler list. */
            std::unordered_map<std::string, handlers::LogHandlerPtr> handlers_;
            /** Process-level filter list. */
            std::unordered_map<std::string, filters::LogFilterPtr> filters_;
            std::string name_;
            /** Whether to propagate to a higher level logger */
            bool propagate_ = true;
            bool disabled_ = false;
            bool connected_for_dispatch_ = false;
    };

    using LoggerPtr = std::shared_ptr<Logger>;

    LoggerPtr get_default_logger(const std::string& name = "");
}
#endif //OWPLOG_LOGGER_H
