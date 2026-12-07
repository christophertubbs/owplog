//
// Created by christopher.tubbs on 10/20/26.
//

#ifndef OWPLOG_LOG_FORMATTER_H
#define OWPLOG_LOG_FORMATTER_H

#include <string>
#include <memory>

#include "owplog/log_record.hpp"
#include "owplog/configuration/configuration.h"

namespace owplog::formatters {
    const std::string DEFAULT_PATTERN = "[%(asctime)s] %(levelname)s %(name)s %(filename)s::%(lineno)d - %(message)s";

    /**
     * @brief Base class for record-to-text formatting.
     * @note Implementations should be thread-safe because one formatter instance
     *       may be shared across worker dispatch cycles.
     */
    class LogFormatter {
        public:
            /** Virtual destructor for polymorphic formatter deletion. */
            virtual ~LogFormatter() = default;
            /**
             * @brief Convert a record to its serialized text representation.
             * @param record Record to format.
             * @return Formatted string output.
             * @pre `record` is a fully initialized log record.
             * @post Does not modify `record`.
             * @throws May throw implementation-defined formatting/allocation exceptions.
             */
            [[nodiscard]] virtual std::string format(const LogRecord& record) const = 0;

            [[nodiscard]]
            const std::string& name() const {
                return this->name_;
            }

            [[nodiscard]]
            const std::string& pattern() const {
                return this->pattern_;
            }

            [[nodiscard]]
            const std::string& datefmt() const {
                return this->datefmt_;
            }

            [[nodiscard]]
            virtual std::string to_string() const noexcept = 0;
        protected:
            std::string name_;
            std::string pattern_;
            std::string datefmt_;
            void apply_configuration(const configuration::FormatterConfiguration& configuration);
    };

    /** Shared-pointer alias for formatter objects. */
    using LogFormatterPtr = std::shared_ptr<LogFormatter>;
} // formatters

#endif //OWPLOG_LOG_FORMATTER_H
