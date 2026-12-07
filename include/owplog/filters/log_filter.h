//
// Created by christopher.tubbs on 10/20/26.
//

#ifndef OWPLOG_LOG_FILTER_H
#define OWPLOG_LOG_FILTER_H

#include <memory>

#include "owplog/configuration/configuration.h"

#include "owplog/log_record.hpp"

namespace owplog::filters {

    /**
     * @brief Base class for runtime record filtering.
     * @note Filter instances may be reused across threads and sinks.
     */
    class LogFilter {
        public:
            /** Virtual destructor for polymorphic filter deletion. */
            virtual ~LogFilter() = default;
            /**
             * @brief Decide whether a record should be processed.
             * @param record Record under evaluation.
             * @return True if record is allowed.
             * @pre `record` is valid for read-only inspection.
             * @post Does not modify `record`.
             * @throws Implementations should avoid throwing; if they do, dispatch may terminate.
             */
            [[nodiscard]] virtual bool allow(const LogRecord& record) const = 0;

            /**
             * @return The name of the handler
             */
            [[nodiscard]]
            const std::string& name() const {
                return this->name_;
            }

            [[nodiscard]]
            virtual std::string to_string() const noexcept = 0;
        protected:
            std::string name_;
            void apply_configuration(const configuration::FilterConfiguration& configuration) {
                this->name_ = configuration.name;
            }
    };

    /** Shared-pointer alias for filter objects. */
    using LogFilterPtr = std::shared_ptr<LogFilter>;
}



#endif //OWPLOG_LOG_FILTER_H
