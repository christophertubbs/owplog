# Logging core

The core connects the point where a message is submitted to the handlers that
write it. A `Logger` represents a named component's thresholds, filters, and
handlers. `LogBus` owns the configured logging session and runs a worker that
looks up the appropriate logger for each queued record. Once a session is
configured, producers can usually return after submission while the worker
performs formatting and output.

```mermaid
flowchart LR
    API["C++ or C ABI submission"] --> Bus["LogBus"]
    Capture["Captured stream text"] --> Bus
    Bus --> Queue["Record queue"]
    Queue --> Worker["Background worker"]
    Worker --> Lookup["Root or named logger lookup"]
    Lookup --> Logger["Logger checks level and filters"]
    Logger --> Handlers["Logger invokes its handlers"]
    Config["LoggingDictConfiguration"] --> Bus
```

## What each header defines

| Header | What it defines |
| --- | --- |
| [core.h](core.h) | An umbrella header that includes the core classes. |
| [log_bus.h](log_bus.h) | `LogBus`, including the process-wide `instance()`, configuration and registries, root and named logger lookup, record submission, worker and capture lifecycle, and handler flushing. |
| [logger.h](logger.h) | `Logger`, `LoggerPtr`, and the dispatch callback aliases. A logger manages a severity threshold, an enabled state, named filters and handlers, and the per-record decision to emit. |

## How to use it

1. In the host, include the [C++ facade](../owplog.h) and configure logging
   before starting producers. The bus builds formatters, filters, handlers,
   and loggers from the supplied configuration. Application threads can use
   the facade directly or hold a `LoggerPtr` from `owplog::getLogger(name)`.
2. Pick a stable component name for lookup. An empty name selects the root
   logger. A previously unseen name inherits the root's settings by cloning
   it. A logger's threshold and filters run before it calls its handlers,
   which can each apply their own checks.
3. Stop producers before shutdown. `flush()` flushes handlers. For a normal
   session exit, `shutdown()` stops capture and requests queue shutdown, joins
   the worker, then flushes handlers.

A `Logger` created directly without a dispatch callback processes records
synchronously. A logger obtained from the configured bus uses the bus's
dispatch callback. For the full record flow, see the
[architecture guide](../../../docs/ARCHITECTURE.md).
