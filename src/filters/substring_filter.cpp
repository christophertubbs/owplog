//
// Created by christopher.tubbs on 10/20/26.
//

#include "owplog/filters/substring_filter.h"

namespace owplog::filters {
    SubstringFilter::SubstringFilter(const std::string &name, const std::string &substring, const bool include) {
        this->name_ = name;
        this->substring_ = substring;
        this->include_ = include;
    }

    SubstringFilter::SubstringFilter(const configuration::FilterConfiguration &configuration) {
        const std::optional<std::string> possible_substring = configuration.extra.find<std::string>("substring");
        if (!possible_substring.has_value()) {
            THROW_INVALID_ARGUMENT("Cannot configure the SubstringFilter named " + this->name_ + "; no substring was given");
        }

        const std::string substring = possible_substring.value();

        if (std::empty(substring)) {
            THROW_INVALID_ARGUMENT("Cannot create the SubstringFilter named " + this->name_ + "; the substring was empty");
        }

        this->substring_ = substring;

        this->include_ = configuration.extra.get<bool>("include", true);

        this->apply_configuration(configuration);
    }

    bool SubstringFilter::allow(const LogRecord &record) const {
        if (this->include_) {
            return record.message.find(this->substring_) != std::string::npos;
        }
        return record.message.find(this->substring_) == std::string::npos;
    }

    [[nodiscard]]
    std::string SubstringFilter::to_string() const noexcept {
        std::string string_representation = get_class_name() + ": '" + this->name() + "' Must ";

        if (not this->include_) {
            string_representation += "Not ";
        }

        string_representation += "Include the Substring '" + this->substring_ + "'";

        return string_representation;
    }
} // owplog