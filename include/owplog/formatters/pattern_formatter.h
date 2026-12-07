//
// Created by christopher.tubbs on 10/20/26.
//

#ifndef OWPLOG_PATTERN_FORMATTER_H
#define OWPLOG_PATTERN_FORMATTER_H

#include "owplog/formatters/log_formatter.h"
#include "owplog/utility.hpp"

namespace owplog::formatters {
    /**
     * @brief Formatter supporting tokenized string patterns.
     */
    class PatternFormatter : public LogFormatter {
        public:
            DECLARE_CLASS_NAME(PatternFormatter);

            explicit PatternFormatter(const configuration::FormatterConfiguration& configuration);

            /**
             * @brief Construct a pattern formatter.
             * @param name The referencable name for the formatter
             * @param pattern Pattern string containing `%` tokens.
             * @param datefmt The format to use when rendering dates
             * @pre `pattern` may be empty; unknown tokens are emitted literally.
             * @post Formatter stores the provided pattern.
             * @throws May propagate allocation failures while storing pattern text.
             */
            explicit PatternFormatter(
                std::string name,
                std::string pattern = DEFAULT_PATTERN,
                std::string datefmt = "%Y-%m-%d %H:%M:%S"
            ) {
                this->name_ = std::move(name);
                this->pattern_ = std::move(pattern);
                this->datefmt_ = std::move(datefmt);
            };
            /**
             * @brief Format one record according to configured token pattern.
             * @param record Record to format.
             * @return Final formatted string.
             * @pre `record` contains values for tokens referenced by the pattern.
             * @post Returns a single-line payload without trailing newline.
             * @throws May propagate allocation failures and stream formatting exceptions.
             */
            [[nodiscard]] std::string format(const LogRecord& record) const override;

            [[nodiscard]]
            std::string to_string() const noexcept override;
    };

} // formatters

#endif //OWPLOG_PATTERN_FORMATTER_H
