#include "owplog/core/log_bus.h"
#include "owplog/formatters/formatters.h"
#include "owplog/handlers/handlers.h"
#include "owplog/filters/filters.h"

#include <algorithm>
#include <atomic>
#include <memory>
#include <utility>
#include <thread>
#include <ranges>
#include "owplog/errors.h"

namespace owplog::core {
    bool LogBus::is_configured() const {
        std::lock_guard lock(this->state_mutex_);
        return this->is_configured_;
    }

    handlers::LogHandlerPtr LogBus::create_handler(
        const configuration::HandlerConfiguration &configuration
    ) const {
        handlers::LogHandlerPtr handler_pointer = handlers::handler_registry().build(configuration);

        if (configuration.formatter.has_value()) {
            const std::string formatter_name = configuration.formatter.value();
            formatters::LogFormatterPtr possible_formatter = utility::find_shared_value(
                this->formatters_,
                formatter_name
            );

            if (possible_formatter == nullptr) {
                const std::string message = "No formatter could be found with the name '" +
                    formatter_name +
                    "' - " +
                    "The handler named '" +
                    handler_pointer->name() +
                    "' cannot be built.";
                THROW_INVALID_ARGUMENT(message);
            }

            handler_pointer->set_formatter(possible_formatter);
        }

        for (const std::string& filter_name : configuration.filters) {
            filters::LogFilterPtr possible_filter = utility::find_shared_value(this->filters_, filter_name);

            if (possible_filter == nullptr) {
                const std::string message = "No filter could be found with the name '" +
                    filter_name +
                    "'. The handler named '" +
                    handler_pointer->name() +
                    "' cannot be built.";
                THROW_INVALID_ARGUMENT(message);
            }

            handler_pointer->add_filter(possible_filter);
        }
        return handler_pointer;
    }

    SharedDispatchCallback LogBus::get_dispatch_callback() {
        std::unique_lock lock{this->state_mutex_};
        if (this->stop_requested_) {
            return nullptr;
        }

        if (this->shared_dispatch_callback_ == nullptr) {
            this->shared_dispatch_callback_ = std::make_shared<DispatchCallback>(
                [this](LogRecord record) -> void {
                    this->enqueue(std::move(record));
                }
            );
        }
        return this->shared_dispatch_callback_;
    }

    LoggerPtr LogBus::create_logger(const configuration::LoggerConfiguration &configuration) {
        LoggerPtr logger = std::make_shared<Logger>();
        logger->name(configuration.name);
        logger->should_propagate(configuration.propagate);
        logger->disabled(configuration.disabled);
        logger->set_level(configuration.level);
        logger->set_dispatcher(this->get_dispatch_callback());
        for (const std::string& handler_name : configuration.handlers) {
            const auto found_handlers = this->handlers_.find(handler_name);

            if (found_handlers == this->handlers_.end()) {
                const std::string message = "Cannot create a Logger by the name '" +
                    configuration.name +
                    "'. No handler by the name of '" +
                    handler_name +
                    "' could be found.";
                THROW_INVALID_ARGUMENT(message);
            }

            logger->add_handler(handler_name, found_handlers->second);
        }

        for (const std::string& filter_name : configuration.filters) {
            const auto found_filter = utility::find_value(this->filters_, filter_name);

            if (found_filter.has_value()) {
                logger->add_filter(found_filter.value());
            } else {
                const std::string message = "Cannot create a Logger by the name '" +
                    configuration.name +
                    "'. No filter by the name of '" +
                    filter_name +
                    "' could be found.";
                THROW_INVALID_ARGUMENT(message);
            }
        }

        this->loggers_.emplace(logger->name(), logger);

        return logger;
    }

    void LogBus::configure_internal(const configuration::LoggingDictConfiguration& configuration) {
        std::lock_guard lock(this->state_mutex_);
        if (this->is_configured_ && !configuration.force) {
            return;
        }

        this->add_filter(filters::filter_registry().create_default());
        for (const auto& [filter_name, filter_configuration] : configuration.filters) {
            const filters::LogFilterPtr filter_pointer = filters::filter_registry().build(filter_configuration);
            this->filters_[filter_name] = filter_pointer;
        }

        this->add_formatter(formatters::formatter_registry().create_default());
        for (const auto& [formatter_name, formatter_configuration] : configuration.formatters) {
            const formatters::LogFormatterPtr formatter_pointer = formatters::formatter_registry().build(
                formatter_configuration
            );
            this->formatters_[formatter_name] = formatter_pointer;
        }

        this->add_handler(handlers::handler_registry().create_default());
        for (const auto& [handler_name, handler_configuration] : configuration.handlers) {
            const handlers::LogHandlerPtr handler_pointer = this->create_handler(handler_configuration);
            this->handlers_[handler_name] = handler_pointer;
        }

        const LoggerPtr new_root = this->create_logger(configuration.root);
        new_root->name(this->root_alias_);
        if (this->root_) {
            *this->root_ = *new_root;
        } else {
            this->root_ = new_root;
        }

        for (const auto& logger : this->loggers_ | std::views::values) {
            logger->set_dispatcher(this->get_dispatch_callback());
        }
        for (const auto& [logger_name, logger_configuration] : configuration.loggers) {
            const LoggerPtr new_logger = this->create_logger(logger_configuration);
            new_logger->name(logger_name);

            LoggerPtr preexisting_logger = utility::find_shared_value(this->loggers_, logger_name);

            if (preexisting_logger == nullptr) {
                this->loggers_.emplace(logger_name, new_logger);
            } else {
                *preexisting_logger = *new_logger;
            }
        }
        this->is_configured_ = true;
    }

    /** @brief Construct LogBus with default info level and pattern formatter. */
    LogBus::LogBus(const configuration::LoggingDictConfiguration& configuration) {
        this->configure_internal(configuration);
        this->internal_start();
    }

    /** @brief Ensure clean shutdown during static teardown. */
    LogBus::~LogBus() {
        this->internal_shutdown();
    }

    /** @brief Start worker thread if not already running. */
    void LogBus::internal_start() {
        std::lock_guard lock(this->state_mutex_);
        if (this->running_) {
            return;
        }
        this->stop_requested_ = false;
        this->capture_stdio();
        this->worker_ = std::thread(&LogBus::worker_loop, this);
        this->running_ = true;
    }

    void LogBus::shutdown() {
        this->internal_shutdown();
    }

    /** @brief Stop stdio capture and terminate worker thread. */
    void LogBus::internal_shutdown() {
        {
            std::lock_guard lock(this->state_mutex_);
            this->stop_stdio_capture();

            this->shared_dispatch_callback_.reset();

            this->stop_requested_ = true;
            if (!this->running_) {
                return;
            }

        }

        this->queue_.request_shutdown();

        if (this->worker_.joinable()) {
            this->worker_.join();
        }
        this->running_ = false;

        this->flush();
    }

    /** @brief Set active formatter or restore default formatter. */
    void LogBus::add_formatter(const formatters::LogFormatterPtr& formatter) {
        std::lock_guard lock(this->state_mutex_);
        this->formatters_[formatter->name()] = formatter;
    }

    /** @brief Append a sink to dispatch list. */
    void LogBus::add_handler(const handlers::LogHandlerPtr& handler) {
        std::lock_guard lock(this->state_mutex_);
        this->handlers_[handler->name()] = handler;
    }

    /** @brief Remove all sinks. */
    void LogBus::clear_handlers() {
        std::lock_guard lock(this->state_mutex_);
        this->handlers_.clear();
    }

    /** @brief Append a process-level filter. */
    void LogBus::add_filter(const filters::LogFilterPtr& filter) {
        std::lock_guard lock(this->state_mutex_);
        this->filters_[filter->name()] = filter;
    }

    /** @brief Remove all process-level filters. */
    void LogBus::clear_filters() {
        std::lock_guard lock(this->state_mutex_);
        this->filters_.clear();
    }

    /** @brief Stop stdout/stderr capture helper. */
    void LogBus::stop_stdio_capture() const {
        if (this->stdio_capture_ && this->stdio_capture_->active()) {
            this->stdio_capture_->stop();
        }
    }

    /** @brief Query whether stdio capture helper is active. */
    bool LogBus::stdio_capture_active() const {
        return this->stdio_capture_ && this->stdio_capture_->active();
    }

    /** @brief Query whether at least one sink is configured. */
    bool LogBus::has_handlers() const {
        std::lock_guard lock(this->state_mutex_);
        return !this->handlers_.empty();
    }

    /**
     * @brief Enqueue a record for asynchronous processing.
     * @param level Record severity.
     * @param message Message text.
     * @param logger_name Logger name text.
     * @param source Source metadata.
     * @param origin Origin metadata.
     * @param rank Optional rank metadata.
     * @param language Optional caller language/runtime label.
     */
    void LogBus::log(
        const LogLevel level,
        const std::string_view& logger_name,
        const std::string_view& message,
        const utility::SourceLocation& source,
        const LogOrigin origin,
        const int rank,
        const std::string_view& language
    ) {

        // Reject disabled sentinel level immediately.
        if (level == LogLevel::Off) {
            return;
        }

        // Record object populated once and moved into queue.
        LogRecord record;
        record.timestamp = std::chrono::system_clock::now();
        record.level = level;
        record.logger_name = std::string(logger_name);
        record.message = std::string(message);

        std::ostringstream thread_id_stream;
        thread_id_stream << std::this_thread::get_id();
        record.thread_id = thread_id_stream.str();

        record.source = source;
        record.origin = origin;
        record.rank = rank;
        record.language = std::string(language);

        if (not this->is_configured()) {
            const LoggerPtr logger = this->getLogger(std::string(logger_name));
            logger->process_record(record);
            return;
        }

        this->internal_start();

        if (!this->running_ || this->stop_requested_) {
            return;
        }

        this->enqueue(std::move(record));
    }

    /** @brief Start stdout/stderr capture helper. */
    bool LogBus::capture_stdio() {
        if ( not this->capture_stdout_ && not this->capture_stderr_) {
            return false;
        }

        if (!this->stdio_capture_) {
            this->stdio_capture_ = std::make_unique<system_io::LogIOCapture>(
                [this](
                    const LogLevel level,
                    const std::string_view& logger_name,
                    const std::string_view& message,
                    const utility::SourceLocation& location,
                    const LogOrigin origin,
                    const int rank
                ) -> void {
                    this->log(level, logger_name, message, location, origin, rank);
                }
            );
        }

        const bool capture_started = this->stdio_capture_->start(this->capture_stdout_, this->capture_stderr_);

        if (capture_started) {
            for (auto& handler : this->handlers_ | std::views::values) {
                if (const auto console_handler = std::dynamic_pointer_cast<handlers::ConsoleHandler>(handler)) {
                    console_handler->set_stdout_descriptor(this->stdio_capture_->get_stdout_write_descriptor());
                    console_handler->set_stderr_descriptor(this->stdio_capture_->get_stderr_write_descriptor());
                }
            }
        }

        return capture_started;
    }

    /** @brief Push record into queue and signal worker. */
    void LogBus::enqueue(LogRecord record) {
        if (record.rank < 0) {
            record.rank = utility::get_rank();
        }
        this->queue_.submit(std::move(record));
    }

    /** @brief Worker loop that drains queue and dispatches to sinks. */
    void LogBus::worker_loop() {
        while (true) {
            // Local record storage for current dispatch unit.
            std::optional<utility::TrackedDispatch<LogRecord>> next_value = this->queue_.listen_for_submission();

            if (!next_value.has_value()) {
                if (this->queue_.accepting_submissions() && !this->stop_requested_) {
                    continue;
                }
                next_value = this->queue_.next();
                if (!next_value.has_value()) {
                    break;
                }
            }

            // Move one record out of queue for processing outside lock.
            LogRecord& record = next_value->get();

            const std::string& logger_name = record.logger_name;

            const LoggerPtr logger = this->getLogger(logger_name);

            logger->process_record(record);
        }
    }

    void LogBus::flush() const {
        std::lock_guard lock(this->state_mutex_);
        std::ranges::for_each(
            this->loggers_ | std::views::values,
            [](const LoggerPtr& logger) {
                logger->flush();
            }
        );

        if (this->root_) {
            this->root_->flush();
        }
    }

    LoggerPtr LogBus::root_logger()  {
        std::lock_guard lock(this->state_mutex_);
        if (this->root_ == nullptr) {
            this->root_ = get_default_logger();
        }
        return this->root_;
    }

    LoggerPtr LogBus::clone_root(const std::string &name) {
        LoggerPtr new_logger = std::make_shared<Logger>(*this->root_logger());
        new_logger->name(name);

        this->loggers_.emplace(name, new_logger);
        return new_logger;
    }

    LoggerPtr LogBus::getLogger(const std::string& name = "") {
        std::lock_guard lock(this->state_mutex_);

        if (name.empty()) {
            return this->root_logger();
        }

        if (!this->is_configured()) {
            const LoggerPtr disconnected_logger = this->clone_root(name);
            return disconnected_logger;
        }

        LoggerPtr possible_logger = utility::find_shared_value(this->loggers_, name);

        if (possible_logger == nullptr) {
            return this->clone_root(name);
        }
        return possible_logger;
    }
} // namespace owplog
