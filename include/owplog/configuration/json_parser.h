#ifndef OWPLOG_CONFIGURATION_JSON_PARSER_H
#define OWPLOG_CONFIGURATION_JSON_PARSER_H

/**
 * @file json_parser.h
 * @brief Parse Python logging dictConfig-style JSON into typed configuration data.
 *
 * Python's logging.config.dictConfig format is a declarative object graph:
 * named formatters, filters, handlers, loggers, and one optional root logger.
 * This header intentionally models that shape instead of immediately building
 * owplog runtime objects. Keeping parsing separate from the application makes it
 * possible to validate input, inspect unsupported options, and map Python
 * concepts to owplog behavior in a small, testable step.
 */

#include "owplog/configuration/configuration.h"

#include <iosfwd>
#include <string>
#include <vector>

namespace owplog::configuration {

    /**
     * @brief One parser diagnostic tied to a JSON path.
     *
     * The parser reports paths such as `$.handlers.file.filename` because JSON has
     * no stable line numbers after Boost.JSON parsing. Paths are stable enough for
     * tests and for showing users which dictConfig entry needs attention.
     */
    struct JsonParserMessage {
        std::string path;
        std::string message;
    };

    /**
     * @brief Collection of non-fatal warnings and fatal parse errors.
     *
     * Warnings are used when the JSON is structurally valid but refers to a missing
     * named formatter/filter/handler. Errors are used when a required field is
     * missing or a known field has the wrong JSON type.
     */
    struct JsonParserResult {
        std::vector<JsonParserMessage> warnings;
        std::vector<JsonParserMessage> errors;

        [[nodiscard]] bool ok() const;
    };


    /**
     * @brief Parse a JSON stream containing a Python logging dictConfig document.
     * @param input Stream containing UTF-8 JSON text.
     * @param result Parser diagnostics appended during parsing.
     * @return Parsed configuration data. Check `result.ok()` before applying it.
     */
    LoggingDictConfiguration parse_logging_dict_config_json(
        std::istream& input,
        JsonParserResult& result
    );

    /**
     * @brief Parse a JSON file containing a Python logging dictConfig document.
     * @param path Filesystem path to read.
     * @param result Parser diagnostics appended during parsing.
     * @return Parsed configuration data. Check `result.ok()` before applying it.
     */
    LoggingDictConfiguration parse_logging_dict_config_json_file(
        const std::string& path,
        JsonParserResult& result
    );

} // namespace owplog::configuration

#endif
