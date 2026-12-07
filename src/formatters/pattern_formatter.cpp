//
// Created by christopher.tubbs on 10/20/26.
//
#include "owplog/formatters/pattern_formatter.h"

namespace owplog::formatters {
    PatternFormatter::PatternFormatter(const configuration::FormatterConfiguration &configuration) {
        this->apply_configuration(configuration);
    }

    /**
     * @brief Format a record using token replacement.
     * @param record Record to format.
     * @return Final formatted string.
     */
    std::string PatternFormatter::format(const LogRecord& record) const {
        return format_log_record(record, this->pattern_, this->datefmt_);
    }

    [[nodiscard]]
    std::string PatternFormatter::to_string() const noexcept {
        return get_class_name() +
            " Pattern: '" + this->pattern() +
            "', Date Format: '" + this->datefmt() + "'";
    }
} // owplog::formatters