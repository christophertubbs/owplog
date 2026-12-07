//
// Created by christopher.tubbs on 6/4/26.
//

#ifndef OWPLOG_CONFIGURATION_H
#define OWPLOG_CONFIGURATION_H

#include <vector>
#include <string>
#include <map>
#include <optional>
#include <variant>
#include <stdexcept>

#include "owplog/log_level.hpp"

namespace owplog::configuration {
    const std::string DEFAULT_DATE_FORMAT = "%Y-%m-%dT%H:%M:%S%z";
    const std::string DEFAULT_MESSAGE_FORMAT = "[%(asctime)s] %(levelname)s %(filename)s:%(lineno)d - %(message)s";
    const std::string DEFAULT_FORMATTER_NAME = "default";
    const std::string DEFAULT_HANDLER_NAME = "default";
    const std::string DEFAULT_FILTER_NAME = "default";

    /**
     * @brief Lossless enough JSON value container for unsupported dictConfig keys.
     *
     * Python dictConfig allows handler/filter/formatter-specific keyword arguments.
     * owplog should not discard those just because this parser does not understand
     * them yet. Known fields are promoted to typed members; unknown fields are kept
     * as DictConfigValue instances in an `extra` map for later application code.
     */
    struct DictConfigValue {
        using Array = std::vector<DictConfigValue>;
        using Object = std::map<std::string, DictConfigValue>;
        using Value = std::variant<
            std::monostate,
            bool,
            long long,
            double,
            std::string,
            Array,
            Object
        >;

        Value value;

        template<concepts::VariantAlternative<Value> T>
        const T& get() const {
            return std::get<T>(this->value);
        }

        template<concepts::VariantAlternative<Value> T>
        const T& get(const std::string& name) const {
            const auto& object = std::get<Object>(this->value);
            return object.at(name).get<T>();
        }

        template<concepts::VariantAlternative<Value> T>
        T get(const std::string& name, const T& default_value) const {
            const auto& object = std::get<Object>(this->value);
            const auto iterator = object.find(name);

            if (iterator == object.end()) {
                return default_value;
            }
            return iterator->second.get<T>();
        }

        template<concepts::VariantAlternative<Value> T, typename O>
        std::optional<O> get(const std::string& name, const std::function<O(T)> transformer) {
            const std::optional<T> possible_value = this->find<T>(name);

            if (not possible_value.has_value()) {
                return std::nullopt;
            }

            return transformer(possible_value.value());
        }

        template<concepts::VariantAlternative<Value> T>
        std::optional<T> find(const std::string& key) const {
            const auto& object = std::get<Object>(this->value);
            const auto iterator = object.find(key);

            if (iterator == object.end()) {
                return std::nullopt;
            }

            return iterator->second.get<T>();
        }

        template<concepts::VariantCompatible<Value> T>
        DictConfigValue& set(std::string key, T new_value) {
            auto& object = std::get<Object>(this->value);
            object[std::move(key)] = {std::move(new_value)};
            return *this;
        }
    };

    struct BaseConfiguration {
        /** Extra parameters required to build the handler **/
        DictConfigValue extra = {.value = DictConfigValue::Object()};

        template<concepts::VariantAlternative<DictConfigValue::Value> T>
        const T get(const std::string& key) const {
            return this->extra.get<T>(key);
        }

        template<concepts::VariantAlternative<DictConfigValue::Value> T>
        const T get(const std::string& key, const T& default_value) const {
            return this->extra.get<T>(key, default_value);
        }

        template<concepts::VariantCompatible<DictConfigValue::Value> T>
        void set(std::string key, T value) {
            this->extra.set(std::move(key), std::move(value));
        }
    };

    /**
     * @brief Named formatter entry from `formatters`.
     *
     * Field names follow Python dictConfig. C++ identifiers use descriptive names
     * for reserved or awkward Python keys: `class` becomes `class_name`, `()` becomes
     * `factory`, and `datefmt` becomes `date_format`.
     */
    struct FormatterConfiguration : BaseConfiguration {
        /** A name to use as a reference **/
        std::string name;
        std::string class_name;
        std::string format = DEFAULT_MESSAGE_FORMAT;
        std::string date_format = DEFAULT_DATE_FORMAT;
        bool validate = true;
        std::optional<DictConfigValue> defaults;
    };

    /**
     * @brief Named filter entry from `filters`.
     *
     * The built-in Python filter form primarily uses `name`, but dictConfig also
     * supports custom classes and factories. Additional constructor arguments are
     * retained in `extra`.
     */
    struct FilterConfiguration : BaseConfiguration {
        std::string name;
        std::string class_name;
    };

    /**
     * @brief Named handler entry from `handlers`.
     *
     * This captures common Python handler settings and common stream/file handler
     * constructor arguments. Handler-specific values such as rotation settings stay
     * in `extra` until a later mapper decides how to support them.
     */
    struct HandlerConfiguration : BaseConfiguration {
        /** A name to use as a reference for the handler - two loggers may share the same handler **/
        std::string name;
        /** The name of the class that this is configuring **/
        std::string class_name;
        /** The log level of the handler **/
        owplog::LogLevel level = LogLevel::Info;
        /** The name of the configured formatter that this will use **/
        std::optional<std::string> formatter = DEFAULT_FORMATTER_NAME;
        /** Optional Filters that will dictate if something gets logged if it is a valid level **/
        std::vector<std::string> filters;
        std::size_t maximum_buffer_size = 1024 * 1024;
        bool enabled = true;
    };

    /**
     * @brief Named logger entry from `loggers`.
     *
     * Python logger names are the map keys, so the name is not duplicated inside
     * this structure. `propagate` and `disabled` are kept because they are important
     * dictConfig semantics even if owplog application code later chooses a limited
     * interpretation.
     */
    struct LoggerConfiguration : BaseConfiguration {
        /** A name to use as a reference **/
        std::string name;
        owplog::LogLevel level = LogLevel::Info;
        std::vector<std::string> handlers;
        std::vector<std::string> filters;
        bool propagate = true;
        bool disabled = false;
    };

    /**
     * @brief Parsed top-level Python logging dictConfig document.
     *
     * `version` must be present and equal to 1 for a valid Python dictConfig. The
     * parser still returns a partially populated structure when errors are present
     * so callers can inspect what was recoverable before deciding whether to apply
     * any settings.
     */
    struct LoggingDictConfiguration : BaseConfiguration {
        int version = 1;
        std::map<std::string, FormatterConfiguration> formatters;
        std::map<std::string, FilterConfiguration> filters;
        std::map<std::string, HandlerConfiguration> handlers;
        std::map<std::string, LoggerConfiguration> loggers;
        LoggerConfiguration root;
        bool force = false;
    };
}
#endif //OWPLOG_CONFIGURATION_H
