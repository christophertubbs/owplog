# Record formatters

Formatters turn structured records into readable text. The same record can
produce a short console line and a more detailed file entry because each
handler can have its own formatter. The handler controls when to write the
text and how to terminate or buffer it.

```mermaid
flowchart LR
    Handler["Handler accepts a LogRecord"] --> Formatter["LogFormatter::format"]
    Pattern["Pattern and date format"] --> Formatter
    Formatter --> Fields["PatternFormatter substitutes record fields"]
    Fields --> Payload["Text payload"]
    Payload --> Destination["Handler writes to its destination"]
```

## What each header defines

| Header | What it defines |
| --- | --- |
| [log_formatter.h](log_formatter.h) | The `LogFormatter` interface, `LogFormatterPtr`, and the default pattern. `format(const LogRecord&) const` returns text without changing the record. Implementations should allow shared use. |
| [pattern_formatter.h](pattern_formatter.h) | `PatternFormatter`, the built-in record-to-text formatter. It takes a name, a pattern, and a date format, or a `FormatterConfiguration`. Substitution uses the record field mappings in [log_record.hpp](../log_record.hpp). |
| [formatters.h](formatters.h) | `formatter_registry()`, the default `PatternFormatter` configuration, and the `REGISTER_LOG_FORMATTER` and `REGISTER_NAMED_LOG_FORMATTER` macros. |

## How to use them

- In a host configuration, define a formatter under `formatters` and reference
  its key in a handler's `formatter` field. A short pattern is
  `%(levelname)s %(name)s - %(message)s`. For wall-clock timestamps, include
  `%(asctime)s` in the pattern and set `datefmt` using date directives such as
  `%Y-%m-%d %H:%M:%S`. The library renders wall-clock time in local time.
- Use the exact tokens listed in [log_record.hpp](../log_record.hpp). For
  example, `%(filename)s` gives the base filename and `%(pathname)s` gives
  the full source string. Unrecognized tokens remain in the output.
- In C++, construct a `PatternFormatter` and call `format(record)` to get
  text or share it with a handler through `set_formatter()`. For a custom
  formatter, implement `LogFormatter`. To load it from configuration, give it
  a constructor accepting `const FormatterConfiguration&` and register its
  class name before configuring the host.

See the [formatter options and field list](../../../docs/CONFIGURATION_ENGINE.md#formatters).
