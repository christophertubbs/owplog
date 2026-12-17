# Record filters

A filter answers one question about a `LogRecord` before the record is written.
Attach a filter to a logger when the decision should apply to all of that
logger's handlers. Attach it to a handler when the rule should apply only to
that destination. For example, a console handler can omit routine retry messages
while a file handler keeps them.

```mermaid
flowchart LR
    Record["LogRecord"] --> Logger{"Logger level and filters pass?"}
    Logger -->|"Yes"| Handler{"Handler level and filters pass?"}
    Logger -->|"No"| Drop["Skip for this logger"]
    Handler -->|"Yes"| Format["Format and write"]
    Handler -->|"No"| Skip["Skip for this handler"]
```

## What each header defines

| Header | What it defines |
| --- | --- |
| [log_filter.h](log_filter.h) | The `LogFilter` interface and shared pointer alias `LogFilterPtr`. Implementations return a decision from `allow(const LogRecord&) const`, have a name, and provide a diagnostic description through `to_string()`. |
| [level_filter.h](level_filter.h) | `LevelFilter`, which keeps records whose severity meets or exceeds a threshold. Configured instances read `level` as a string, such as `"WARNING"`. |
| [substring_filter.h](substring_filter.h) | `SubstringFilter`, a case-sensitive literal search of the unformatted message. Its configuration requires a nonempty `substring`. Set `include` to `false` to omit matches. The default keeps matches. |
| [filters.h](filters.h) | `filter_registry()`, the built-in registrations, and the `REGISTER_LOG_FILTER` and `REGISTER_NAMED_LOG_FILTER` macros for extensions. The default factory entry is a `LevelFilter`. |

## How to use them

- In JSON, define a named filter under `filters`. Give it a `name`, its
  `class` such as `SubstringFilter`, and any class-specific options. Reference
  its key in the `filters` list of the root logger, a named logger, or a handler.
  All filters attached at a given stage must allow the record for it to pass.
- In C++, construct a built-in filter as a shared pointer and pass it to
  `Logger::add_filter()` or `LogHandler::add_filter()` before starting producers.
  For a custom predicate, implement `LogFilter`. To construct it from
  configuration, provide a constructor taking `const FilterConfiguration&`
  and register the class name before configuring the host.

For complete JSON examples, see the
[filters section of the configuration guide](../../../docs/CONFIGURATION_ENGINE.md#filters).
