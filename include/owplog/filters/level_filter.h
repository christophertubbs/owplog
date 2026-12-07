//
// Created by christopher.tubbs on 10/20/26.
//

#ifndef OWPLOG_LEVELFILTER_H
#define OWPLOG_LEVELFILTER_H
#include "owplog/filters/log_filter.h"
#include "owplog/log_record.hpp"
#include "owplog/configuration/configuration.h"
#include "owplog/utility.hpp"

namespace owplog::filters {
    /**
     * @brief Filter that keeps records at or above a minimum level.
     */
    class LevelFilter final : public LogFilter {
        public:
            DECLARE_CLASS_NAME(LevelFilter)

            /**
             * @brief Construct a minimum-level filter.
             * @param min_level Minimum allowed level.
             * @pre `min_level` is a valid @ref LogLevel enumerator.
             * @post Filter stores the threshold for subsequent `allow()` calls.
             * @throws No intentional exceptions.
             */
            explicit LevelFilter(const std::string& name, LogLevel min_level = LogLevel::Info);

            explicit LevelFilter(const configuration::FilterConfiguration& configuration);

            /**
             * @brief Apply level-threshold filtering.
             * @param record Record under evaluation.
             * @return True when record level is >= configured minimum.
             * @pre None.
             * @post Filter state is unchanged.
             * @throws No intentional exceptions.
             */
            [[nodiscard]] bool allow(const LogRecord& record) const override;
            [[nodiscard]]
            std::string to_string() const noexcept override;
        private:
            /** Minimum allowed level threshold. */
            LogLevel min_level_;
    };

} // owplog

#endif //OWPLOG_LEVELFILTER_H
