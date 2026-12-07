//
// Created by christopher.tubbs on 10/20/26.
//

#include "owplog/filters/level_filter.h"

namespace owplog::filters {
    LevelFilter::LevelFilter(const std::string &name, const LogLevel min_level) {
        this->name_ = name;
        this->min_level_ = min_level;
    }

    LevelFilter::LevelFilter(const configuration::FilterConfiguration &configuration) {
        const std::optional<std::string> level = configuration.extra.find<std::string>("level");
        if (!level.has_value()) {
            THROW_INVALID_ARGUMENT("Cannot configure a LevelFilter - no level was given");
        }
        this->min_level_ = parse_log_level(level.value());

        this->apply_configuration(configuration);
    }

    bool LevelFilter::allow(const LogRecord &record) const {
        return record.level >= this->min_level_;
    }

    [[nodiscard]] std::string LevelFilter::to_string() const noexcept {
        return get_class_name() +
            ": Name='" + this->name() +
            "', Minimum Level='" + log_level_to_string(this->min_level_) + "'";
    }
} // owplog