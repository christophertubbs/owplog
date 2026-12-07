//
// Created by christopher.tubbs on 5/28/26.
//

#ifndef OWPLOG_LOGHANDLER_H
#define OWPLOG_LOGHANDLER_H

#include <filesystem>

#include "owplog/filters/filters.h"
#include "owplog/utility.hpp"
#include "owplog/configuration/configuration.h"

#include <memory>
#include <mutex>
#include <string>
#include <atomic>
#include <stdexcept>

#include "owplog/formatters/formatters.h"

namespace owplog::handlers {
    /**
     * @brief Base class for output destinations.
     * @note Handler implementations must tolerate concurrent producer activity because
     *       dispatch is asynchronous and may involve multiple handler instances.
     */
    class LogHandler {
        public:
            enum class ErrorPolicy {
                Ignore,
                Throw,
                Count,
                Disable,
                Stderr,
                Stdout
            };

            /** Virtual destructor for polymorphic handler deletion. */
            virtual ~LogHandler() = default;

            /**
             * @brief Add a handler-local filter.
             * @param filter Filter to append.
             * @pre `filter` should be non-null for useful filtering.
             * @post Filter is appended to handler-local filter list.
             * @throws May propagate allocation failures when growing filter storage.
             */
            virtual void add_filter(const filters::LogFilterPtr& filter);

            /**
             * @brief Remove all handler-local filters.
             * @pre None.
             * @post Handler-local filter list is empty.
             * @throws No intentional exceptions.
             */
            virtual void clear_filters();

            /**
             * @brief Evaluate handler-local filters.
             * @param record Record under evaluation.
             * @return True when all filters allow this record.
             * @pre `record` is valid for read-only inspection.
             * @post Handler state is unchanged.
             * @throws No intentional exceptions.
             */
            virtual bool should_log(const LogRecord& record) const;

            virtual void set_maximum_buffer_size(std::size_t size);

            virtual void set_error_policy(ErrorPolicy policy);

            /**
             * @brief Emit one preformatted record.
             *
             * This orchestrates the writing and error handling
             *
             * @param record Original record metadata.
             * @post Handler has attempted to persist/emit the record.
             * @throws Implementation-defined I/O exceptions if enabled.
             */
            void emit(const LogRecord& record);
            /**
             * @brief Flush handler output buffers.
             * @pre None.
             * @post Buffered handler data is requested to be flushed to underlying medium.
             * @throws Implementation-defined I/O exceptions if enabled.
             */
            virtual void flush();
            bool is_enabled() const;
            virtual void enable();
            virtual void disable();
            virtual void set_error_limit(std::size_t limit);

            /**
             * @return The name of the handler
             */
            [[nodiscard]]
            const std::string& name() const {
                return this->name_;
            }

            void set_formatter(const formatters::LogFormatterPtr& formatter) {
                this->formatter_ = formatter;
            }

            formatters::LogFormatterPtr get_formatter() {
                if (not this->formatter_) {
                    this->formatter_ = formatters::formatter_registry().create_default();
                }
                return this->formatter_;
            }

            void set_level(const LogLevel level) {
                this->level_ = level;
            }

            const LogLevel& get_level() const {
                return this->level_;
            }

            [[nodiscard]]
            virtual std::string to_string() const noexcept = 0;
        protected:
            /**
             * Processes the record as appropriate for this handler
             *
             * This differs from emit in that this performs the actual writing
             *
             * @param record The record to handle
             * @param pre_formatted_message A message that had already been formatted by the emitter
             */
            virtual void handle_record(const LogRecord& record, const std::string& pre_formatted_message) = 0;
            void apply_configuration(const configuration::HandlerConfiguration& configuration);

            void reset_error_count();

            /** The maximum number of bytes that may be written prior to flushing */
            std::size_t maximum_buffer_size_ = 1024 * 1024;
            /** A buffer to write to prior flushing */
            std::string buffer_;

            virtual void handle_error(const std::string& message);
            /** Mutex protecting handler-local filter list. */
            mutable std::mutex filter_mutex_;
            /** Handler-local filters applied before emission. */
            utility::ProtectedVector<filters::LogFilterPtr> filters_;
            ErrorPolicy error_policy_{ErrorPolicy::Ignore};
            std::size_t error_count_ = 0;
            bool enabled_ = true;
            std::size_t error_limit_ = 5;
            LogLevel level_ = LogLevel::Info;
            formatters::LogFormatterPtr formatter_;
            std::string name_;
    };

    /** Shared-pointer alias for handler objects. */
    using LogHandlerPtr = std::shared_ptr<LogHandler>;
}
#endif //OWPLOG_LOGHANDLER_H
