#include "owplog/core/logger.h"
#include "owplog/formatters/formatters.h"
#include "owplog/handlers/handlers.h"

#include <algorithm>
#include <memory>
#include <utility>
#include <thread>
#include <ranges>

namespace owplog::core {
    bool Logger::is_configured() const noexcept {
        std::lock_guard lock(this->state_mutex_);
        return this->has_handlers();
    }

    /** @brief Update process-level threshold. */
    void Logger::set_level(LogLevel level) noexcept {
        std::lock_guard lock(this->state_mutex_);
        this->level_ = level;
    }

    /** @brief Read process-level threshold. */
    LogLevel Logger::level() const noexcept {
        std::lock_guard lock(this->state_mutex_);
        return this->level_;
    }

    /** @brief Append a sink to dispatch list. */
    void Logger::add_handler(const handlers::LogHandlerPtr& handler) noexcept {
        std::lock_guard lock(this->state_mutex_);
        this->handlers_[handler->name()] = handler;
    }

    void Logger::add_handler(const std::string &handler_name, const handlers::LogHandlerPtr &handler) noexcept {
        std::lock_guard lock(this->state_mutex_);
        this->handlers_[handler_name] = handler;
    }

    /** @brief Remove all sinks. */
    void Logger::clear_handlers() {
        std::lock_guard lock(this->state_mutex_);
        this->handlers_.clear();
    }

    /** @brief Append a process-level filter. */
    void Logger::add_filter(const filters::LogFilterPtr& filter) noexcept {
        std::lock_guard lock(this->state_mutex_);
        this->filters_[filter->name()] = filter;
    }

    void Logger::add_filter(const std::string &filter_name, const filters::LogFilterPtr &filter) noexcept {
        std::lock_guard lock(this->state_mutex_);
        this->filters_[filter_name] = filter;
    }

    /** @brief Remove all process-level filters. */
    void Logger::clear_filters() {
        std::lock_guard lock(this->state_mutex_);
        this->filters_.clear();
    }

    /** @brief Query whether at least one sink is configured. */
    bool Logger::has_handlers() const noexcept {
        std::lock_guard lock(this->state_mutex_);
        return !this->handlers_.empty();
    }

    /**
     * @brief Evaluate process-level filters.
     * @param record Record under evaluation.
     * @return True when all filters allow the record.
     */
    bool Logger::passes_filters(const LogRecord& record) const {
        std::lock_guard lock(this->state_mutex_);
        return std::ranges::all_of(
            this->filters_ | std::views::values,
            [&record](const filters::LogFilterPtr& filter) {
                return filter && filter->allow(record);
            }
        );
    }

    bool Logger::message_level_is_valid(const LogLevel &level) const {
        std::lock_guard lock(this->state_mutex_);
        return not this->disabled_ &&
            this->level_ != LogLevel::Off &&
            static_cast<int>(this->level_) <= static_cast<int>(level);
    }

    void Logger::set_dispatcher(const SharedDispatchCallback& dispatch_function) {
        this->dispatcher_ = dispatch_function;
        this->connected_for_dispatch_ = true;
    }

    /**
     * @brief Enqueue a record for asynchronous processing.
     * @param level Record severity.
     * @param message Message text.
     * @param source Source metadata.
     * @param origin Origin metadata.
     * @param rank Optional rank metadata.
     * @param language Optional caller language/runtime label.
     */
    void Logger::log(
        const LogLevel level,
        const std::string_view& message,
        const utility::SourceLocation& source,
        const LogOrigin origin,
        const int rank,
        const std::string_view& language
    ) {
        // Record object populated once and moved into queue.
        LogRecord record;
        record.timestamp = std::chrono::system_clock::now();
        record.level = level;
        record.logger_name = this->name_;
        record.message = std::string(message);

        std::ostringstream thread_id_stream;
        thread_id_stream << std::this_thread::get_id();
        record.thread_id = thread_id_stream.str();

        record.source = source;
        record.origin = origin;
        record.rank = rank >= 0 ? rank : utility::get_rank();
        record.language = std::string(language);

        const SharedDispatchCallback dispatcher = this->dispatcher_.lock();

        if (dispatcher) {
            (*dispatcher)(std::move(record));
        } else if (not this->connected_for_dispatch_) {
            this->process_record(record);
        } else {
            // If the dispatcher can't be locked, but was present, we're no longer a functional logger
            this->disabled(true);
        }
    }

    void Logger::process_record(const LogRecord &record) const {
        std::lock_guard lock(this->state_mutex_);

        if (not this->message_level_is_valid(record.level)) {
            return;
        }

        if (not this->passes_filters(record)) {
            return;
        }


        for (const auto& handler : this->handlers_ | std::views::values) {
            handler->emit(record);
        }
    }

    void Logger::flush() const {
        std::lock_guard lock(this->state_mutex_);
        std::ranges::for_each(
            this->handlers_ | std::views::values,
            [](const auto& handler) -> void {
                handler->flush();
            }
        );
    }

    LoggerPtr get_default_logger(const std::string &name) {
        LoggerPtr logger = std::make_shared<Logger>();

        logger->name(name);
        logger->add_handler(handlers::handler_registry().create_default());

        return logger;
    }

    std::string Logger::to_string() const noexcept {
        return "Logger '" +
            this->name() +
            "': Level=" + log_level_to_string(this->level()) +
            ", " + std::to_string(this->handlers_.size()) ;
    }
} // namespace owplog
