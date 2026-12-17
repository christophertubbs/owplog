# Log handlers

A handler owns one output destination. When a logger sends it a record, the
handler checks its own level and filters, formats the accepted record, and
passes the text to the destination-specific implementation. A console and a
file can therefore have different thresholds and formats even when they receive
records from the same logger.

```mermaid
flowchart LR
    Logger["Logger passes a LogRecord"] --> Checks{"Handler enabled, level and filters pass?"}
    Checks -->|"No"| Skip["No output"]
    Checks -->|"Yes"| Format["Apply the configured formatter"]
    Format --> Sink["handle_record"]
    Sink --> Console["ConsoleHandler writes to a descriptor"]
    Sink --> File["FileHandler buffers text for its file"]
    Format -. "Exception" .-> Policy["LogHandler error policy"]
    Sink -. "Exception" .-> Policy
```

## What each header defines

| Header | What it defines |
| --- | --- |
| [log_handler.h](log_handler.h) | `LogHandler` and `LogHandlerPtr`. The base class implements `emit()`, filtering, severity gating, formatter selection, and the error policies `Ignore`, `Count`, `Throw`, and `Disable`. Subclasses supply `handle_record()` and can override `flush()`. |
| [console_handler.h](console_handler.h) | `ConsoleHandler`, which writes through stdout and stderr descriptors. The defaults route errors and higher to stderr and skip captured stdout/stderr records whose text was already sent to the original stream. |
| [file_handler.h](file_handler.h) | `FileHandler`, which opens a file in append or truncate mode and buffers formatted lines. The buffer is written when it reaches the configured threshold or when the handler is flushed. |
| [handlers.h](handlers.h) | `handler_registry()`, built-in `ConsoleHandler` and `FileHandler` registrations, and the `REGISTER_LOG_HANDLER` and `REGISTER_NAMED_LOG_HANDLER` macros. The default factory entry is `ConsoleHandler`. |
| [router.h](router.h) | The unfinished `LogRouter` design. It derives a key from a record pattern and is intended to select or create a child handler per key. Child construction remains declared without an implementation, and the built-in registry leaves the router disabled. |

## How to use them

- Define handlers under `handlers` in the configuration and attach their keys
  to the root or a named logger. A `FileHandler` uses the `path` option and
  appends by default. Include an existing parent directory in that path,
  such as `./application.log`. Set `append` to `false` to truncate on open.
- Use the console options `stderr_for_errors` and `suppress_captured_streams`
  to control stream selection and duplicate output. During capture the bus
  gives console handlers the saved destination descriptors so the logging
  output can go straight to the original destination.
- To implement a destination in C++, derive from `LogHandler` and write the
  supplied text in `handle_record()`. Provide `to_string()` for diagnostics
  and override `flush()` if you buffer data. To construct the handler from
  configuration, provide a constructor accepting `const HandlerConfiguration&`
  and register its class name before configuring the host.

See the [handler configuration examples](../../../docs/CONFIGURATION_ENGINE.md#handlers).
