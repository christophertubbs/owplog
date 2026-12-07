//
// Created by christopher.tubbs on 11/16/26.
//

#include "owplog/formatters/log_formatter.h"

namespace owplog::formatters {
    void LogFormatter::apply_configuration(const configuration::FormatterConfiguration &configuration) {
        this->name_ = configuration.name;
        this->datefmt_ = configuration.date_format;
        this->pattern_ = configuration.format;
    }
}
