# Standard stream capture

OWPLog can turn existing stdout and stderr text into log records while keeping
the text visible at its original destination. It redirects the process's
standard descriptors to pipes. A reader thread for each selected stream sends
bytes to the saved destination and also breaks the text into lines for logging.
Working at the descriptor level lets this capture include C stdio, Fortran
runtime output written to those descriptors, and direct descriptor writes.

```mermaid
flowchart LR
    App["Existing stdout or stderr writer"] --> FD["Standard descriptor"]
    FD --> Pipe["Capture pipe"]
    Pipe --> Reader["Per-stream reader thread"]
    Reader -->|"Bytes"| Saved["Saved original destination"]
    Reader -->|"Nonempty lines"| Callback["LogFunction callback"]
    Callback --> Record["Captured stream record"]
    Console["OWPLog console output"] --> Saved
```

## What each header defines

| Header | What it defines |
| --- | --- |
| [capture.h](capture.h) | `LogIOCapture` starts and stops capture for the selected streams and reports whether it is active. `StreamState` tracks one stream's descriptors, reader thread, logger name, level, and origin. `LogFunction` is the callback that receives each captured line and its metadata. |
| [descriptor.h](descriptor.h) | Wrappers for POSIX descriptor operations such as `fileno`, `dup`, `dup2`, `pipe`, `read`, and `close`. `OperationResult` reports success or error, `DescriptorResult` adds a descriptor, and `ReadResult` adds a byte count and explicit end-of-file detection. |

## Follow a stream through capture

1. Capture finds the standard descriptor and flushes its C stream to the
   original destination. It duplicates the descriptor, creates a pipe, and
   redirects the standard descriptor to the pipe's write end. Closing the extra
   write descriptor leaves writers using the same standard descriptor number.
2. The reader tees each chunk back to the saved destination and assembles
   nonempty lines for the callback. Stdout lines use logger `stdout`,
   `LogLevel::Info`, and `LogOrigin::CapturedStdout`. Stderr lines use
   `stderr`, `LogLevel::Error`, and `LogOrigin::CapturedStderr`. A final
   partial line can be delivered when the reader exits.
3. On shutdown, capture flushes the redirected stream and restores its
   original destination. Once the last pipe writer closes, the reader can
   drain to end-of-file. Capture joins the reader before closing the saved
   destination descriptor. The host's standard descriptor stays open.

This design works when the original destination is a terminal or a file. Linux
kernel `tee` operates between pipes, and using it would still require managing
redirection, pipe consumption, and line assembly. A C++ stream adapter works
on the streams that explicitly use it. Descriptor redirection also catches
writers elsewhere in the process that use the same descriptors.

## How to use it

The logging core owns capture during normal use. It supplies a callback that
queues records and lets its console handlers borrow the saved destination
descriptors so console output can bypass the capture pipe.

If you are integrating `LogIOCapture` directly, create it with a callback
that can run on either reader thread. Copy the logger name and message if you
retain them beyond that callback because they arrive as string views. Check
`start(capture_stdout, capture_stderr)` for success and account for exceptions
from descriptor setup. Use one owner for the process-wide redirection, stop
other users of the saved descriptors before calling `stop()`, and let the
capture object own descriptor cleanup.

When using the descriptor helpers directly, check `success()` or call
`throw_if_failed()` before consuming a result. A zero-byte successful read
means end-of-file. `read_descriptor_into_buffer()` retries interrupted reads
up to its attempt limit, and `write_all()` handles partial writes and
interrupted writes. The current capture reader uses a single POSIX `write`
for each chunk it forwards to the original destination.

See [capture.cpp](../../../src/system_io/capture.cpp) and
[posix_descriptor.cpp](../../../src/system_io/posix_descriptor.cpp).
