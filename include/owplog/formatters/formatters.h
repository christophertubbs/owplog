//
// Created by christopher.tubbs on 10/20/26.
//

#ifndef OWPLOG_FORMATTERS_H
#define OWPLOG_FORMATTERS_H

#include "owplog/formatters/log_formatter.h"
#include "owplog/formatters/pattern_formatter.h"
#include "owplog/utility.hpp"

namespace owplog::formatters {
    using DefaultFormatter = PatternFormatter;

    inline configuration::FormatterConfiguration default_formatter_configuration() {
        return {
            .name = configuration::DEFAULT_FORMATTER_NAME,
            .class_name = DefaultFormatter::get_class_name(),
            .format = configuration::DEFAULT_MESSAGE_FORMAT,
            .date_format = configuration::DEFAULT_DATE_FORMAT
        };
    }

    using Formatter_Factory = utility::GenericFactory<LogFormatter, LogFormatterPtr, configuration::FormatterConfiguration>;
    inline Formatter_Factory& formatter_registry() {
        static Formatter_Factory& factory = []() -> Formatter_Factory& {
            Formatter_Factory& registry = Formatter_Factory::instance();

            registry.register_default_type<DefaultFormatter>();
            registry.set_default_constructor([&registry]() -> LogFormatterPtr {
                return registry.build(default_formatter_configuration());
            });
            return registry;
        }();

        return factory;
    }

    template<typename T>
    struct FormatterRegistrar {
        explicit FormatterRegistrar(const char* name) {
            formatter_registry().register_type<T>(name);
        }
    };

    #define OWPL_FORMATTER_LOG_CONCAT_IMPL(a, b) a##b
    #define OWPL_FORMATTER_LOG_CONCAT(a, b) OWPL_FORMATTER_LOG_CONCAT_IMPL(a, b)

    #define REGISTER_NAMED_LOG_FORMATTER(NAME, TYPE) \
        namespace { \
            const FormatterRegistrar<TYPE> \
                OWPL_FORMATTER_LOG_CONCAT(formatter_registration_, __COUNTER__){NAME}; \
        }

    /**
     * @brief Register a log formatter and name it based off of its type
     *
     * REGISTER_LOG_FORMATTER(some_library::MyFormatter)
     *
     * and
     *
     * REGISTER_LOG_FORMATTER(MyFormatter)
     *
     * Are different. The first will be keyed on 'some_library::MyFormatter' and the other will be keyed on 'MyFormatter'
     *
     * @param TYPE A Log Formatter Type
     */
    #define REGISTER_LOG_FORMATTER(TYPE) REGISTER_NAMED_LOG_FORMATTER(#TYPE, TYPE)
}
#endif //OWPLOG_FORMATTERS_H
