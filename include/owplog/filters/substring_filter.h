//
// Created by christopher.tubbs on 10/20/26.
//

#ifndef OWPLOG_SUBSTRING_FILTER_H
#define OWPLOG_SUBSTRING_FILTER_H
#include "owplog/configuration/configuration.h"
#include "owplog/filters/log_filter.h"
namespace owplog::filters {
    /**
     * @brief Filter that either includes or excludes log records that have a specified substring
     */
    class SubstringFilter final : public LogFilter {
        public:
            DECLARE_CLASS_NAME(SubstringFilter)

            /**
             * @brief Construct a minimum-level filter.
             * @param name The name for the filter for reference
             * @param substring The substring to consider.
             * @param include If true, only allow messages that have the substring, otherwise only include messages that don't have the substring
             * @post Filter stores the threshold for subsequent `allow()` calls.
             * @throws No intentional exceptions.
             */
            explicit SubstringFilter(const std::string& name, const std::string& substring, bool include = true);

            explicit SubstringFilter(const configuration::FilterConfiguration& configuration);

            /**
             * @brief Apply level-threshold filtering.
             * @param record Record under evaluation.
             * @return True when record message contains the substring and include_ is true or message doesn't include it and include_ is false
             * @pre None.
             * @post Filter state is unchanged.
             * @throws No intentional exceptions.
             */
            [[nodiscard]] bool allow(const LogRecord& record) const override;

            [[nodiscard]]
            std::string to_string() const noexcept override;
        private:
            /** Minimum allowed level threshold. */
            std::string substring_;
            /** Whether to only include messages that bear the substring or to exclude messages that have the substring **/
            bool include_;
    };

} // owplog

#endif //OWPLOG_SUBSTRING_FILTER_H
