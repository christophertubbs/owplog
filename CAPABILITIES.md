# OWPLog capabilities

OWPLog is an in-process logging library for Linux. A C++ host configures the
logger and manages its lifetime. C++, C, Python, and Fortran components can
submit messages, and the host can also collect text that components already
write to stdout and stderr. For build and installation instructions, start
with the [README](README.md).

## What works today

| Capability | What it provides |
| --- | --- |
| Native logging | The C++ API submits severity-tagged messages to root or named loggers and can attach call-site metadata. After configuration, a background worker consumes queued records and invokes handlers. [C++ API](include/owplog/owplog.h) · [Logging core](src/core/log_bus.cpp) |
| C ABI and language bindings | The C ABI accepts a logger name, severity, message, and optional source, language, and rank metadata. Python connects standard `logging` through `OwplogHandler` or calls the ABI through `OWPLogAPI`. Fortran provides a compiled module with string conversion and optional source-location macros. [Interop overview](interop/README.md) |
| Console and file output | `ConsoleHandler` sends errors and higher to stderr by default. `FileHandler` buffers text and opens its file in append or truncate mode. One logger can send records to several handlers, each with its own threshold, filters, and format. [Handlers](include/owplog/handlers/README.md) |
| Named-logger routing | An exact logger name can select a configured set of destinations. An unconfigured name takes its settings from the root logger when the bus creates it. For example, `solver` and `driver` can each write to a different fixed file. [Root and named loggers](docs/CONFIGURATION_ENGINE.md#root-and-named-loggers) |
| Filtering and formatting | Severity thresholds apply at the logger and handler. Built-in filters check severity or match a case-sensitive substring in the message. The pattern formatter can include timestamps, component names, source locations, process and thread IDs, origin, language, and rank. [Filters](docs/CONFIGURATION_ENGINE.md#filters) · [Formatters](docs/CONFIGURATION_ENGINE.md#formatters) |
| Standard stream capture | When the configured bus starts, it redirects the process’s stdout and stderr through pipes, forwards bytes to the original destinations, and submits nonempty lines as records. Stdout becomes `INFO` under logger `stdout`. Stderr becomes `ERROR` under logger `stderr`. [Capture implementation](src/system_io/capture.cpp) |
| Configuration and extensions | The host can supply typed C++ configuration or load JSON shaped like Python’s `dictConfig`. C++ extensions can register custom handlers, formatters, and filters by class name before the host applies its configuration. [Configuration guide](docs/CONFIGURATION_ENGINE.md) |
| Build artifacts | CMake builds the C++ archive `libowplog.a` and can build the shared C interface `libowplog_c.so`, Fortran archive and compiler module, and pure-Python wheel. Fortran can link through the shared C interface or the static C++ core. [Build targets](CMakeLists.txt) · [Fortran build target](interop/fortran/CMakeLists.txt) |

## Gotchas

- **A configured logger needs destinations.** List the intended handlers on
  the root and on each explicitly configured named logger. An empty handler
  list on a named logger can silently drop its records even when the C ABI
  detects handlers elsewhere in the bus. [Logger dispatch](src/core/logger.cpp) ·
  [C ABI fallback](src/owplog_c_api.cpp)
- **Bindings must reach the host’s logger instance.** A client that reaches a
  separate core with no configured handlers takes the C ABI’s synchronous
  stdout/stderr fallback. This prints severity, logger name, and message only.
  A host capturing stdout/stderr can then collect that text under the stream
  name instead of the component’s original logger. For embedded Python,
  select the host’s library before the shared Python client initializes.
  [Python library selection](interop/python/README.md#advanced-native-host-and-hpc-use) ·
  [C ABI implementation](src/owplog_c_api.cpp)
- **Capture changes process-wide file descriptors.** Configuring the bus starts
  capture on both streams. Buffered output may arrive later, and pipe writes
  can block. The built-in console handler skips captured records by default
  because capture already forwards the original text. The capture reader uses
  a single write per chunk, so a short write can truncate the forwarded copy.
  [LogBus startup](src/core/log_bus.cpp) · [Stream capture implementation](src/system_io/capture.cpp)
- **A handler flush and queue drain are separate.** `owplog::flush()` flushes
  handler buffers while records can still be queued. Finish producers before
  shutdown. Submission copies record data and takes locks, and the queue has
  no configured size limit. A slow destination can allow records to accumulate.
  [Queue and dispatch](include/owplog/utility.hpp) · [Shutdown and flush](src/core/log_bus.cpp)
- **File paths are resolved from the process’s working directory.** Set
  `FileHandler.path` to a path with an existing parent directory, such as
  `./application.log`. The C++ `basicConfig(filename)` overload currently
  passes a `filename` key where `FileHandler` expects `path`. Use an explicit
  file handler configuration for file output. [C++ helper](include/owplog/owplog.h) ·
  [File handler](src/handlers/file_handler.cpp)
- **Handler errors can be silent.** The default C++ error policy ignores
  exceptions from formatting and destination writes during emission. Opening
  the destination during configuration can still throw.
  [Handler error handling](src/handlers/log_handler.cpp) · [Default policy](include/owplog/handlers/log_handler.h)
- **Configuration parsing and application can fail separately.** Missing
  named references appear as parser warnings and can fail when the host builds
  runtime objects. Use exact class names and put class-specific options
  directly inside their entries. For format strings, use the documented token
  spellings. Unknown tokens stay literal, and sequential substitution can
  replace token-like text introduced by another field. [Configuration diagnostics](docs/CONFIGURATION_ENGINE.md#loading-and-diagnostics) ·
  [Record placeholders](docs/CONFIGURATION_ENGINE.md#exact-record-placeholders)
- **Plan how to place the native artifacts.** Use CMake targets in the same
  build or copy the headers and libraries to a prefix. The wheel contains the
  Python bridge and needs a separately supplied `libowplog_c.so` and its
  shared dependencies. Fortran consumers need a compiler compatible with the
  generated `.mod` file. Static OWPLog archives can still depend on shared Boost
  and language runtimes. [Native placement](README.md#install-or-use-the-native-libraries) ·
  [Interop overview](interop/README.md)

## Incomplete features and open limits

| Area | Current state |
| --- | --- |
| JSON record serialization | `JSONCodec` can encode individual records to JSON text or bytes. Round-trip decoding fails because the encoder nests `file`, `line`, and `function` under `source`, and the decoder looks at the top level. The codec is separate from the handler pipeline. The built-in file handler has no structured JSON Lines mode, and callers using the codec manage record framing themselves. [Codec implementation](src/serialization/json_codec.cpp) · [Serialization guide](include/owplog/serialization/README.md) |
| Dynamic log routing | `LogRouter` sketches selecting or creating child handlers from record fields such as rank. The constructor leaves the routing settings unused, child creation has no implementation, and the handler registry leaves the type disabled. For fixed destinations, use the named-logger routing described above. [Router declaration](include/owplog/handlers/router.h) · [Handler registry](include/owplog/handlers/handlers.h) |
| Configuration and logger hierarchy | Dotted logger names are exact names. The parser stores `propagate` without implementing parent dispatch and ignores Python’s incremental configuration and factory hooks. JSON configuration has no live reload or stream-capture switches. [Configuration options](docs/CONFIGURATION_ENGINE.md#json-syntax-and-top-level-options) · [Logger lookup](src/core/log_bus.cpp) |
| Shutdown and restart | The bus stops capture and joins its readers before joining the worker. A capture reader submitting a final line can contend for the bus lock while shutdown holds it and waits for the reader, creating a possible teardown stall. Pending console output can also encounter destination descriptors that capture already closed. Treat shutdown as the end of the session. The dispatch queue stays closed after shutdown. [Bus lifecycle](src/core/log_bus.cpp) · [Capture teardown](src/system_io/capture.cpp) · [Queue shutdown](include/owplog/utility.hpp) |
| MPI and interprocess delivery | Rank is metadata. The native rank helper returns `0`, callers can provide a rank, and Python can obtain one through `mpi4py`. The project has no MPI handler, cross-process collector, or transport for shipping records between ranks. [Native rank helper](include/owplog/utility.hpp) · [Python rank handling](interop/python/owplog_api.py) |
