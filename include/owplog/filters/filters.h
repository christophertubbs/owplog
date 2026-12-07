//
// Created by christopher.tubbs on 10/20/26.
//

#ifndef OWPLOG_FILTERS_H
#define OWPLOG_FILTERS_H
#include "substring_filter.h"
#include "owplog/filters/log_filter.h"
#include "owplog/utility.hpp"
#include "owplog/configuration/configuration.h"
#include "owplog/filters/level_filter.h"

namespace owplog::filters {
    using DefaultFilter = LevelFilter;
    inline configuration::FilterConfiguration default_filter_configuration() {
        configuration::FilterConfiguration configuration = {
            .name = configuration::DEFAULT_FILTER_NAME,
            .class_name = DefaultFilter::get_class_name()
        };
        configuration.extra.set(std::string("level"), log_level_to_string(LogLevel::Info));
        return configuration;
    }

    using FilterFactory = utility::GenericFactory<LogFilter, LogFilterPtr, configuration::FilterConfiguration>;

    inline FilterFactory& filter_registry() {
        static FilterFactory& factory = []() -> FilterFactory& {
            FilterFactory& registry = FilterFactory::instance();

            registry.register_default_type<DefaultFilter>();
            registry.register_type<LevelFilter>();
            registry.register_type<SubstringFilter>();

            registry.set_default_constructor(
                [&registry]() -> LogFilterPtr {
                    return registry.build(default_filter_configuration());
                }
            );
            return registry;
        }();

        return factory;
    }

    template<typename T>
    struct FilterRegistrar {
        explicit FilterRegistrar(const char* name) {
            filter_registry().register_type<T>(name);
        }
    };

    #define OWPL_FILTER_LOG_CONCAT_IMPL(a, b) a##b
    #define OWPL_FILTER_LOG_CONCAT(a, b) OWPL_FILTER_LOG_CONCAT_IMPL(a, b)

    #define REGISTER_NAMED_LOG_FILTER(NAME, TYPE) \
    namespace { \
        const FilterRegistrar<TYPE> \
            OWPL_FILTER_LOG_CONCAT(filter_registration_, __COUNTER__){NAME}; \
    }

    /**
     * @brief Register a log handler and name it based off of its type
     *
     * REGISTER_LOG_FILTER(some_library::MyFilter)
     *
     * and
     *
     * REGISTER_LOG_FILTER(MyFilter)
     *
     * Are different. The first will be keyed on 'some_library::MyFilter' and the other will be keyed on 'MyFilter'
     *
     * @param TYPE A Log filter Type
     */
    #define REGISTER_LOG_FILTER(TYPE) REGISTER_NAMED_LOG_FILTER(#TYPE, TYPE)
}
#endif //OWPLOG_FILTERS_H
