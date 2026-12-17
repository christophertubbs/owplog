# OWPLog public headers

Start here when you want to configure logging from C++ or submit messages
through the C ABI. These headers also define the record, severity levels, and
source metadata that travel through the library. Links to the subsystem
READMEs are below.

```mermaid
flowchart LR
    Native["C++ host or component"] --> Cpp["owplog.h"]
    Foreign["C client or language binding"] --> CAbi["c_api.h"]
    Cpp --> Core["Logging core"]
    CAbi -->|"When handlers are configured"| Core
    CAbi -->|"Without configured handlers"| Stdio["Direct stdout or stderr"]
    Core --> Record["LogRecord and LogLevel"]
    Record --> Output["Filters, formatters and handlers"]
```

## What each header defines

| Header | What it defines |
| --- | --- |
| [owplog.h](owplog.h) | C++ entry points for configuration, named loggers, severity-specific logging, flushing handlers, and shutdown. The logging macros can attach the call site's source information. |
| [c_api.h](c_api.h) | C-compatible severity constants, the `owplog_log_meta` struct, the `owplog_logger_log`, `owplog_logger_log_ex`, and `owplog_logger_log_full` functions, and convenience macros for C and C++ callers. |
| [log_level.hpp](log_level.hpp) | The ordered `LogLevel` enum and conversion helpers. The integer parser uses the next defined threshold at or above the supplied value, bounded by `Trace` and `Off`. The text parser ignores case and surrounding whitespace and accepts aliases such as `warn` and `fatal`. |
| [log_record.hpp](log_record.hpp) | The `LogRecord` payload and `LogOrigin` classification. Records carry message and logger text, severity, source location, wall-clock and monotonic timestamps, and process, thread, language, and rank information. This header also maps record fields to text placeholders. |
| [concepts.h](concepts.h) | C++20 constraints for factory registration, shared pointers, map lookup, variant alternatives, and logger-like types. These concepts give the corresponding templates explicit requirements. |
| [errors.h](errors.h) | `WrappedError`, `throw_error`, and exception macros such as `THROW_INVALID_ARGUMENT`. A wrapped exception retains its standard exception base and adds source location, timestamp, and thread information. |
| [utility.hpp](utility.hpp) | Shared infrastructure, including `SourceLocation`, text and time helpers, `DispatchQueue`, `TrackedDispatchQueue`, `ProtectedVector`, `GenericFactory`, and `ScopeHandler`. The core uses the queues for dispatch. Configuration registries use the factory to map class names to constructors. |

## How to use these headers

- In a C++ host, include `owplog/owplog.h`, link the native library, and load a
  configuration with `owplog::configureFromJSON()` or pass a typed configuration
  to `owplog::configure()`. Use `OWPLOG_LOG` with a named logger when you want the
  macro to capture the source location. Call `owplog::shutdown()` after producers
  finish. Follow the build and placement instructions in the
  [repository README](../../README.md).
- For ABI clients, use the declarations from `owplog/c_api.h` and link or load the
  C interface. Use `owplog_logger_log` for a message and the extended forms when
  you have metadata. The C++ host owns configuration and shutdown. See the
  [C API interop guide](../../docs/C_API_INTEROP_GUIDE.md).
- For an extension that receives records, use `LogRecord` and `LogLevel` in the
  C++ callback or class. Treat the origin as the source channel, such as
  `CAbi` or `CapturedStdout`, and use the logger name for the component.

## Subsystems

- [Configuration](configuration/README.md)
- [Logging core](core/README.md)
- [Filters](filters/README.md)
- [Formatters](formatters/README.md)
- [Handlers](handlers/README.md)
- [Serialization](serialization/README.md)
- [Standard stream capture and descriptors](system_io/README.md)
