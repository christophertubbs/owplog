# Logging configuration

This directory defines the data used to configure a logging session. Think of
the configuration as a set of named parts and references between them. A
formatter describes the text for a record, a handler points to its formatter and
filters, and the root or a named logger lists its handlers. C++ callers can build
that data directly or parse it from JSON using the same configuration types.

```mermaid
flowchart LR
    Json["JSON stream or file"] --> Parser["json_parser.h"]
    Parser --> Diagnostics["JsonParserResult"]
    Parser --> Config["LoggingDictConfiguration"]
    Cpp["C++ configuration objects"] --> Config
    Config --> Root["Root and named logger settings"]
    Root --> Handler["Named handlers"]
    Root --> Filter["Named filters"]
    Handler --> Filter
    Handler --> Formatter["Named formatters"]
```

## What each header defines

| Header | What it defines |
| --- | --- |
| [configuration.h](configuration.h) | `LoggingDictConfiguration` holds the version, root logger, and maps of named objects. The entries use `LoggerConfiguration`, `HandlerConfiguration`, `FormatterConfiguration`, and `FilterConfiguration`. `BaseConfiguration` supplies an `extra` object for class-specific options, stored as recursive `DictConfigValue` variants. |
| [json_parser.h](json_parser.h) | `parse_logging_dict_config_json()` for streams and `parse_logging_dict_config_json_file()` for files. Both return typed configuration and append path-qualified warnings and errors to a caller-supplied `JsonParserResult`. |

## How to use it

- For a host loading a file, call `owplog::configureFromJSON()`. It reports
  parser warnings, throws on parse errors, and applies the configuration on
  success. Use the parser functions directly when you need to inspect
  diagnostics before applying the result. Check `result.ok()` and read both
  `warnings` and `errors`. A missing reference can be a parser warning and still
  prevent the core from building the requested configuration.
- For programmatic setup, fill a `LoggingDictConfiguration`, give entries
  matching map keys and names, and refer to those keys in the logger and handler
  lists. Pass the result to `owplog::configure()`. Set `force` deliberately if
  you intend to apply configuration to an already configured bus.
- Place class-specific JSON keys directly in the entry, for example `path`
  inside a `FileHandler` object. The parser stores these in `extra` for the
  concrete class to interpret. Use the exact stored type when reading a
  `DictConfigValue`. For example, a JSON boolean and the string `"true"` are
  distinct, and a typed lookup can throw on a mismatched alternative.

The configuration resembles Python's `dictConfig` and implements OWPLog's
supported fields and built-in classes. For supported keys, a complete file, and
diagnostics, see the [configuration guide](../../../docs/CONFIGURATION_ENGINE.md).
