//
// Created by christopher.tubbs on 6/1/26.
//

#ifndef OWPLOG_HANDLERS_H
#define OWPLOG_HANDLERS_H

#include "owplog/handlers/console_handler.h"
#include "owplog/handlers/log_handler.h"
#include "owplog/handlers/file_handler.h"
// The Router is disabled for now until it matures
//#include "owplog/handlers/router.h"
#include "owplog/utility.hpp"

namespace owplog::handlers {
    using handlers::LogHandlerPtr;

    using DefaultHandler = ConsoleHandler;

    inline configuration::HandlerConfiguration default_handler_configuration() {
        return {
            .name = configuration::DEFAULT_HANDLER_NAME,
            .class_name = DefaultHandler::get_class_name()
        };
    }
    using Handler_Factory = utility::GenericFactory<handlers::LogHandler, LogHandlerPtr, configuration::HandlerConfiguration>;

    inline Handler_Factory& handler_registry() {
        static Handler_Factory& factory = []() -> Handler_Factory& {
            Handler_Factory& registry = Handler_Factory::instance();

            registry.register_default_type<DefaultHandler>();
            // File Handler should end up being registered rather than hard codded
            registry.register_type<FileHandler>();
            registry.register_type<ConsoleHandler>();
            //registry.register_type<LogRouter>("LogRouter");

            registry.set_default_constructor([&registry]() -> LogHandlerPtr {
                return registry.build(default_handler_configuration());
            });
            return registry;
        }();

        return factory;
    }

    template<typename T>
    struct HandlerRegistrar {
        explicit HandlerRegistrar(const char* name) {
            handler_registry().register_type<T>(name);
        }
    };

    #define OWPL_LOG_CONCAT_IMPL(a, b) a##b
    #define OWPL_LOG_CONCAT(a, b) OWPL_LOG_CONCAT_IMPL(a, b)

    #define REGISTER_NAMED_LOG_HANDLER(NAME, TYPE) \
        namespace { \
            const owplog::handlers::HandlerRegistrar<TYPE> \
                OWPL_LOG_CONCAT(handler_registration_, __COUNTER__){NAME}; \
        }

    /**
     * @brief Register a log handler and name it based off of its type
     *
     * REGISTER_LOG_HANDLER(some_library::MyHandler)
     *
     * and
     *
     * REGISTER_LOG_HANDLER(MyHandler)
     *
     * Are different. The first will be keyed on 'some_library::MyHandler' and the other will be keyed on 'MyHandler'
     *
     * @param TYPE A Log Handler Type
     */
    #define REGISTER_LOG_HANDLER(TYPE) REGISTER_NAMED_LOG_HANDLER(#TYPE, TYPE)
}
#endif //OWPLOG_HANDLERS_H
