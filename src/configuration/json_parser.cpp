#include "owplog/configuration/json_parser.h"

#include <boost/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <string>

#include "owplog/utility.hpp"

namespace owplog::configuration {
namespace {

namespace json = boost::json;

/**
 * @brief Append a non-fatal diagnostic.
 *
 * Missing references are warnings because a caller may intentionally load
 * partial configuration fragments before combining them.
 */
void add_warning(JsonParserResult& result, std::string path, std::string message) {
    result.warnings.push_back({std::move(path), std::move(message)});
}

/**
 * @brief Append a fatal parser diagnostic.
 *
 * Type mismatches are errors because applying a known dictConfig field with the
 * wrong type would require guessing user intent.
 */
void add_error(JsonParserResult& result, std::string path, std::string message) {
    result.errors.push_back({std::move(path), std::move(message)});
}

bool is_known_key(const std::vector<std::string>& known_keys, const std::string& key) {
    return std::find(known_keys.begin(), known_keys.end(), key) != known_keys.end();
}

std::string to_std_string(const json::string_view value) {
    return {value.data(), value.size()};
}

/**
 * @brief Convert arbitrary Boost.JSON values into DictConfigValue.
 *
 * This is used only for unknown or handler-specific keys. Known dictConfig keys
 * are parsed through stricter helpers below so the caller gets useful type
 * errors instead of a loosely typed value.
 */
DictConfigValue to_config_value(const json::value& value) {
    using Kind = boost::json::kind;

    switch (value.kind()) {
        case Kind::null:
            return {std::monostate{}};
        case Kind::bool_:
            return {value.as_bool()};
        case Kind::int64:
            return {value.as_int64()};
        case Kind::double_:
            return {value.as_double()};
        case Kind::array: {
            DictConfigValue::Array result;
            const auto& array = value.as_array();
            result.reserve(array.size());
            for (const auto& element : array) {
                result.emplace_back(to_config_value(element));
            }
            return {result};
        }
        case Kind::object: {
            DictConfigValue::Object result;

            for (const auto& [key, entry] : value.as_object()) {
                result.emplace(std::string(key.data(), key.size()), to_config_value(entry));
            }

            return {result};
        }
        case Kind::string: {
            const auto& str = value.as_string();
            return {std::string(str.data(), str.size())};
        }
        default:
            throw std::runtime_error("Unknown Boost.JSON value kind encountered");
    }
}

/**
 * @brief Preserve unsupported keys without allowing them to mask known fields.
 */
DictConfigValue collect_extra(
    const json::object& object,
    const std::vector<std::string>& known_keys
) {
    std::map<std::string, DictConfigValue> extra;
    for (const auto& [key, item] : object) {
        if (!is_known_key(known_keys, key)) {
            extra.emplace(key, to_config_value(item));
        }
    }
    return {extra};
}

const json::value* find_value(const json::object& object, const char* key) {
    const auto found = object.find(key);
    if (found == object.end()) {
        return nullptr;
    }
    return &found->value();
}

/**
 * @brief Attempt to get the raw string value from a key on a json object
 * @param object A json object
 * @param key The key to try and get off of the json object
 * @param path The path to this JSON object
 * @param result A collection of messages that may be thrown later
 * @param strict Whether to outright fail if a value could not be found
 * @return The value on the json object if it was there. nullopt otherwise.
 */
std::optional<std::string> optional_string(
    const json::object& object,
    const char* key,
    const std::string& path,
    JsonParserResult& result,
    const bool strict = false
) {
    const json::value* value = find_value(object, key);

    if (value == nullptr && strict) {
        add_error(result, path, std::string("There is no value for '") + key + "'");
        return std::nullopt;
    }
    if (value == nullptr || value->is_null()) {
        return std::nullopt;
    }
    if (!value->is_string()) {
        add_error(result, path + "." + key, "expected a string, but got a " + std::string(typeid(value).name()) );
        return std::nullopt;
    }
    return std::string(value->as_string().c_str());
}

std::optional<bool> optional_bool(
    const json::object& object,
    const char* key,
    const std::string& path,
    JsonParserResult& result
) {
    const json::value* value = find_value(object, key);
    if (value == nullptr || value->is_null()) {
        return std::nullopt;
    }
    if (!value->is_bool()) {
        add_error(result, path + "." + key, "expected a boolean");
        return std::nullopt;
    }
    return value->as_bool();
}

std::optional<int> optional_int(
    const json::object& object,
    const char* key,
    const std::string& path,
    JsonParserResult& result
) {
    const json::value* value = find_value(object, key);
    if (value == nullptr || value->is_null()) {
        return std::nullopt;
    }
    if (!value->is_int64()) {
        add_error(result, path + "." + key, "expected an integer");
        return std::nullopt;
    }
    return static_cast<int>(value->as_int64());
}

/**
 * @brief Parse Python level names and numeric thresholds into owplog levels.
 *
 * Python uses NOTSET as value 0. owplog does not have a distinct NOTSET level,
 * so the parser maps it to Trace, the lowest available threshold.
 */
std::optional<LogLevel> optional_level(
    const json::object& object,
    const char* key,
    const std::string& path,
    JsonParserResult& result
) {
    const json::value* value = find_value(object, key);
    if (value == nullptr || value->is_null()) {
        return std::nullopt;
    }
    if (value->is_int64()) {
        return owplog::parse_log_level(static_cast<int>(value->as_int64()));
    }
    if (!value->is_string()) {
        add_error(result, path + "." + key, "expected a string or integer log level");
        return std::nullopt;
    }

    try {
        return owplog::parse_log_level(value->as_string());
    } catch (const std::invalid_argument& invalid_argument_error) {
        add_error(
            result,
            path + "." + key,
            "unknown log level '" + std::string(value->as_string()) + "'"
        );
    }

    return std::nullopt;
}

std::vector<std::string> optional_string_list(
    const json::object& object,
    const char* key,
    const std::string& path,
    JsonParserResult& result
) {
    std::vector<std::string> values;
    const json::value* value = find_value(object, key);
    if (value == nullptr || value->is_null()) {
        return values;
    }
    if (!value->is_array()) {
        add_error(result, path + "." + key, "expected an array of strings");
        return values;
    }

    std::size_t index = 0;
    for (const json::value& item : value->as_array()) {
        if (item.is_string()) {
            values.emplace_back(item.as_string().c_str());
        } else {
            add_error(
                result,
                path + "." + key + "[" + std::to_string(index) + "]",
                "expected a string"
            );
        }
        ++index;
    }
    return values;
}

std::optional<DictConfigValue> optional_config_value(
    const json::object& object,
    const char* key
) {
    const json::value* value = find_value(object, key);
    if (value == nullptr || value->is_null()) {
        return std::nullopt;
    }
    return to_config_value(*value);
}

const json::object* optional_object(
    const json::object& object,
    const char* key,
    const std::string& path,
    JsonParserResult& result
) {
    const json::value* value = find_value(object, key);
    if (value == nullptr || value->is_null()) {
        return nullptr;
    }
    if (!value->is_object()) {
        add_error(result, path + "." + key, "expected an object");
        return nullptr;
    }
    return &value->as_object();
}

FormatterConfiguration parse_formatter(
    const json::object& object,
    const std::string& path,
    JsonParserResult& result
) {
    FormatterConfiguration configuration;
    const std::optional<std::string> class_name = optional_string(object, "class", path, result);
    configuration.class_name = class_name.value_or("");
    configuration.format = optional_string(object, "format", path, result).value_or(configuration.format);
    configuration.date_format = optional_string(object, "datefmt", path, result).value_or(configuration.date_format);
    configuration.validate = optional_bool(object, "validate", path, result).value_or(configuration.validate);
    configuration.defaults = optional_config_value(object, "defaults");
    configuration.extra = collect_extra(
        object,
        {"class", "()", "format", "datefmt", "style", "validate", "defaults"}
    );
    return configuration;
}

FilterConfiguration parse_filter(
    const json::object& object,
    const std::string& path,
    JsonParserResult& result
) {
    FilterConfiguration configuration;
    std::optional<std::string> possible_class_name = optional_string(object, "class", path, result);
    if (possible_class_name.has_value()) {
        configuration.class_name = possible_class_name.value();
    }
    std::optional<std::string> possible_filter_name = optional_string(object, "name", path, result, true);
    if (possible_filter_name.has_value()) {
        configuration.name = possible_filter_name.value();
    }
    configuration.extra = collect_extra(object, {"class", "()", "name"});
    return configuration;
}

HandlerConfiguration parse_handler(
    const json::object& object,
    const std::string& path,
    JsonParserResult& result
) {
    HandlerConfiguration configuration;
    std::optional<std::string> possible_class_name = optional_string(object, "class", path, result);
    if (possible_class_name.has_value()) {
        configuration.class_name = possible_class_name.value();
    }
    configuration.level = optional_level(object, "level", path, result).value_or(configuration.level);
    configuration.formatter = optional_string(object, "formatter", path, result);
    configuration.filters = optional_string_list(object, "filters", path, result);
    configuration.extra = collect_extra(
        object,
        {"class", "()", "level", "formatter", "filters"}
    );
    return configuration;
}

LoggerConfiguration parse_logger(
    const json::object& object,
    const std::string& path,
    JsonParserResult& result
) {
    LoggerConfiguration configuration;
    configuration.level = optional_level(object, "level", path, result).value_or(configuration.level);
    configuration.handlers = optional_string_list(object, "handlers", path, result);
    configuration.filters = optional_string_list(object, "filters", path, result);
    configuration.propagate = optional_bool(object, "propagate", path, result).value_or(true);
    configuration.disabled = optional_bool(object, "disabled", path, result).value_or(false);
    configuration.extra = collect_extra(object, {"level", "handlers", "filters", "propagate", "disabled"});
    return configuration;
}

/**
 * @brief Parse a dictConfig map with user-defined names.
 *
 * The caller supplies the destination map so all named sections share the same
 * strict "section value must be an object" behavior without coupling this helper
 * to the top-level LoggingDictConfiguration type.
 */
template<typename Configuration>
void parse_named_configurations(
    const json::object& root,
    const char* key,
    std::map<std::string, Configuration>& destination,
    JsonParserResult& result,
    Configuration (*parse_one)(const json::object&, const std::string&, JsonParserResult&)
) {
    const json::object* section = optional_object(root, key, "$", result);
    if (section == nullptr) {
        return;
    }

    for (const auto& item : *section) {
        const std::string name = to_std_string(item.key());
        const std::string path = std::string("$.") + key + "." + name;
        if (!item.value().is_object()) {
            add_error(result, path, "expected an object");
            continue;
        }

        destination.emplace(name, parse_one(item.value().as_object(), path, result));
    }
}

/**
 * @brief Check links between named dictConfig sections.
 *
 * Reference checks are warnings rather than errors because this parser is an
 * analysis step. Application code may merge several parsed documents or provide
 * built-in handlers before final validation.
 */
void validate_references(
    const LoggingDictConfiguration& configuration,
    JsonParserResult& result
) {
    for (const auto& [name, handler] : configuration.handlers) {
        if (handler.formatter.has_value() && configuration.formatters.find(*handler.formatter) == configuration.formatters.end()) {
            add_warning(
                result,
                "$.handlers." + name + ".formatter",
                "formatter '" + *handler.formatter + "' is not defined"
            );
        }
        for (const std::string& filter : handler.filters) {
            if (configuration.filters.find(filter) == configuration.filters.end()) {
                add_warning(
                    result,
                    "$.handlers." + name + ".filters",
                    "filter '" + filter + "' is not defined"
                );
            }
        }
    }

    for (const auto& [name, logger] : configuration.loggers) {
        for (const std::string& handler : logger.handlers) {
            if (configuration.handlers.find(handler) == configuration.handlers.end()) {
                add_warning(
                    result,
                    "$.loggers." + name + ".handlers",
                    "handler '" + handler + "' is not defined"
                );
            }
        }
        for (const std::string& filter : logger.filters) {
            if (configuration.filters.find(filter) == configuration.filters.end()) {
                add_warning(
                    result,
                    "$.loggers." + name + ".filters",
                    "filter '" + filter + "' is not defined"
                );
            }
        }
    }

    for (const std::string& handler : configuration.root.handlers) {
        if (configuration.handlers.find(handler) == configuration.handlers.end()) {
            add_warning(result, "$.root.handlers", "handler '" + handler + "' is not defined");
        }
    }
    for (const std::string& filter : configuration.root.filters) {
        if (configuration.filters.find(filter) == configuration.filters.end()) {
            add_warning(result, "$.root.filters", "filter '" + filter + "' is not defined");
        }
    }
}

LoggingDictConfiguration parse_root_object(
    const json::object& root,
    JsonParserResult& result
) {
    LoggingDictConfiguration configuration;
    configuration.version = optional_int(root, "version", "$", result).value_or(configuration.version);

    parse_named_configurations(root, "formatters", configuration.formatters, result, parse_formatter);
    parse_named_configurations(root, "filters", configuration.filters, result, parse_filter);
    parse_named_configurations(root, "handlers", configuration.handlers, result, parse_handler);
    parse_named_configurations(root, "loggers", configuration.loggers, result, parse_logger);

    if (const json::object* root_logger = optional_object(root, "root", "$", result)) {
        configuration.root = parse_logger(*root_logger, "$.root", result);
    }

    configuration.extra = collect_extra(
        root,
        {
            "version",
            "disable_existing_loggers",
            "incremental",
            "formatters",
            "filters",
            "handlers",
            "loggers",
            "root"
        }
    );

    if (configuration.version != 1) {
        add_error(result, "$.version", "only dictConfig version 1 is supported");
    }

    validate_references(configuration, result);
    return configuration;
}

} // namespace

bool JsonParserResult::ok() const {
    return this->errors.empty();
}

LoggingDictConfiguration parse_logging_dict_config_json(
    std::istream& input,
    JsonParserResult& result
) {
    const std::string document{
        std::istreambuf_iterator<char>(input),
        std::istreambuf_iterator<char>()
    };

    boost::system::error_code error_code;
    const json::value parsed = json::parse(document, error_code);
    if (error_code) {
        add_error(result, "$", "invalid JSON: " + error_code.message());
        return {};
    }

    if (!parsed.is_object()) {
        add_error(result, "$", "expected a top-level JSON object");
        return {};
    }

    return parse_root_object(parsed.as_object(), result);
}

LoggingDictConfiguration parse_logging_dict_config_json_file(
    const std::string& path,
    JsonParserResult& result
) {
    std::ifstream input(path);
    if (!input) {
        add_error(result, "$", "unable to open JSON configuration file '" + path + "'");
        return {};
    }

    return parse_logging_dict_config_json(input, result);
}

} // namespace owplog::configuration
