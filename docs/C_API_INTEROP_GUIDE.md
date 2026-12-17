# owplog C API Interop Guide

This guide is for people who need to send log messages into `owplog` from C, C++, Python, Fortran, or another language that can call C functions.

The fast version: link or load `libowplog_c`, include or reproduce the declarations from `include/owplog/c_api.h`, then call one of the logging functions.

## Pick Your Language

- C: see [C Minimum](#c-minimum)
- C++: see [C++ Minimum](#c-minimum-1)
- Python: see [Python Minimum](#python-minimum)
- Fortran: see [Fortran Minimum](#fortran-minimum)
- Other languages: see [Other Languages](#other-languages)
- Details: see [Low Level Guide](#low-level-guide)

## Bare Minimum Concepts

The C API is intentionally constrained. Foreign-language code can submit log records, but it does not configure the main logger.

That means:

- Your C, Python, or Fortran component can say "log this message."
- The host C++ application decides where messages go: console, file, captured stdio, filters, formatting, and shutdown.
- The core normally initializes a default console handler. The C API uses direct stdout/stderr output when the core has no handlers.

Pass the logical logger name on each call. Use `owplog_logger_log` for a message,
`owplog_logger_log_ex` for optional metadata, or `owplog_logger_log_full`
when your binding needs to pass metadata as individual arguments.

See [Function Reference](#function-reference) for the declarations and argument defaults.

## Build

Build the shared C ABI library:

```bash
cmake --preset core-abi
cmake --build --preset core-abi
```

The library target is `owplog_c`.

The preset writes the Linux shared library to `build/core-abi/libowplog_c.so`.
With a custom build directory, use the location produced by your generator:

```text
libowplog_c.so
```

Header:

```text
include/owplog/c_api.h
```

## C Minimum

Use this when writing C code or when you just want the smallest possible integration.

```c
#include "owplog/c_api.h"

int main(void) {
    owplog_logger_log(
        OWPLOG_LOG_INFO,
        "c.component",
        "hello from C"
    );

    return 0;
}
```

Compile/link shape:

```bash
cc app.c -I/path/to/owplog/include -L/path/to/owplog/build/core-abi -lowplog_c
```

If the runtime loader cannot find `libowplog_c.so`, set a loader path:

```bash
LD_LIBRARY_PATH=/path/to/owplog/build/core-abi ./a.out
```

## C++ Minimum

If you are writing C++ but deliberately using the C ABI:

```cpp
#include "owplog/c_api.h"

int main() {
    owplog_logger_log(
        OWPLOG_LOG_INFO,
        "cpp.component",
        "hello from C++ through the C ABI"
    );
}
```

If you are inside the core C++ application, prefer the native C++ logger API. Use the C ABI when you are crossing a language boundary, loading plugins, or matching the integration style used by non-C++ code.

## Python Minimum

Python can call the C ABI with `ctypes`.

```python
import ctypes

OWPLOG_LOG_INFO = 20

lib = ctypes.CDLL("libowplog_c.so")
lib.owplog_logger_log.argtypes = [
    ctypes.c_int,
    ctypes.c_char_p,
    ctypes.c_char_p,
]
lib.owplog_logger_log.restype = None

lib.owplog_logger_log(
    OWPLOG_LOG_INFO,
    b"python.component",
    b"hello from Python",
)
```

If Python cannot load the shared library, pass an absolute path:

```python
lib = ctypes.CDLL("/absolute/path/to/libowplog_c.so")
```

For standard Python logging integration, install the wheel and attach
`owplog.OwplogHandler` to a Python logger. Supply `libowplog_c.so` separately and
set `OWPLOG_LIBRARY_PATH` to its directory. See the [Python package guide](../interop/python/README.md)
for build, installation, and embedded-host library selection.

## Fortran Minimum

Fortran should use `ISO_C_BINDING`.

```fortran
program app
  use, intrinsic :: iso_c_binding
  implicit none

  interface
    subroutine owplog_logger_log(level, logger_name, message) bind(C, name="owplog_logger_log")
      import :: c_int, c_char
      integer(c_int), value :: level
      character(kind=c_char), dimension(*) :: logger_name
      character(kind=c_char), dimension(*) :: message
    end subroutine
  end interface

  call owplog_logger_log(20_c_int, "fortran.component" // c_null_char, "hello from Fortran" // c_null_char)
end program app
```

For a CMake consumer, enable Fortran and build with `OWPLOG_BUILD_FORTRAN=ON`.
When CMake finds a Fortran compiler, link your target to `OWPLOG::fortran` and
import `owplog_logger_mod`. The module's `owplog_log` and `owplog_log_ex`
helpers handle C string termination. See the
[Fortran module](../interop/fortran/owplog_logger_mod.f90).

## Other Languages

If your language can call C functions from a shared library, you need to map these C types:

```c
int
const char*
struct owplog_log_meta*
```

Start by binding only:

```c
void owplog_logger_log(int level, const char* logger_name, const char* message);
```

Then add metadata after the basic call works.

## Tips And Tricks

- Start with `owplog_logger_log`. It is the lowest-friction path.
- Use stable logger names such as `python.routing`, `fortran.model`, or `plugin.reader`.
- Keep strings alive for the duration of the C call. Do not pass pointers to temporary memory that can disappear before the function returns.
- For nullable metadata strings, use `owplog_logger_log_ex`.
- Use `OWPLOG_LOG_INFO` from C/C++. In Python or other languages, use the numeric value `20`.
- If you see output on stdout/stderr instead of the configured logger, the host process probably has not configured owplog handlers yet.
- If dynamic loading fails, check the shared library path first, not the logger code.
- In Python, always set `argtypes` before calling through `ctypes`. It catches many mistakes early.
- In Fortran, always add `c_null_char` to strings passed directly to C.
- For high-volume loops, avoid formatting large strings unless the message is actually useful.

## Common Problems

### The message prints, but not in the expected format

The C ABI fallback path is probably active. Fallback output goes straight to stdout/stderr and does not apply the main C++ formatter.

Check that the host configured the shared logging core and that your component calls into the same native library instance. A standalone client can also use the core's default console handler.

### Python says it cannot find `libowplog_c.so`

Use an absolute path with `ctypes.CDLL`, or set `LD_LIBRARY_PATH` before launching Python.

### Fortran output has garbage characters

The string was probably not null-terminated. Add `// c_null_char`, or use `interop/fortran/owplog_logger_mod.f90`.

### Metadata does not show up

Metadata is only useful when the upstream logger path is active and the formatter includes metadata tokens such as source location, rank, or language.

### The process exits before final messages appear

The core logger is asynchronous. After producers finish, the C++ host can call `owplog::shutdown()` to drain queued output.

## Design Philosophy

The C ABI is deliberately small.

Cross-language logging is most reliable when the boundary is boring. Every extra feature at the ABI boundary creates more ways for Python, Fortran, C, C++, plugins, and process shutdown order to disagree.

The design splits responsibility:

- Foreign-language components submit records.
- The host process owns logger configuration.
- The C ABI provides direct fallback output when the core has no handlers.

This keeps the integration useful in two situations:

- A fully configured application where all languages feed into one central logger.
- A standalone component test where no C++ host logger exists yet, but messages still need to be visible.

The C ABI does not configure sinks, filters, formatters, stdio capture, flushing, or shutdown because those are process-level responsibilities. If a Python module or Fortran library could reconfigure the logger, it could accidentally break the main application.

## API Scope

The C API allows:

1. Submitting log messages.
2. Supplying a logical logger name with each message.
3. Supplying optional file, line, function, language, and rank metadata.
4. Automatic stdout/stderr fallback when the core has no handlers.

The C API does not allow:

- Logger initialization.
- Adding handlers.
- Setting levels.
- Setting formatters.
- Adding filters.
- Starting/stopping stdio capture.
- Flush/shutdown lifecycle control.

## Low Level Guide

This section is for people writing wrappers, bindings, or runtime integration code.

### Header And Library

Header:

```text
include/owplog/c_api.h
```

Shared library target:

```text
owplog_c
```

Linux shared library name:

```text
libowplog_c.so
```

### Log Levels

```c
typedef enum owplog_log_level {
    OWPLOG_LOG_TRACE = 0,
    OWPLOG_LOG_DEBUG = 10,
    OWPLOG_LOG_INFO = 20,
    OWPLOG_LOG_WARNING = 30,
    OWPLOG_LOG_ERROR = 40,
    OWPLOG_LOG_CRITICAL = 50,
    OWPLOG_LOG_OFF = 60
} owplog_log_level;
```

The ABI takes a C `int`. Nonstandard values round up to the next defined
threshold. Values at or below 0 map to `TRACE`, and values above 50 map to
`OFF`. The ABI drops messages mapped to `OFF`.

### Metadata Struct

```c
typedef struct owplog_log_meta {
    const char* file;
    int line;
    const char* function;
    const char* language;
    int rank;
} owplog_log_meta;
```

Field meaning:

- `file`: source file path or name.
- `line`: source line number. Use `0` when unknown.
- `function`: function, subroutine, method, or procedure name.
- `language`: caller language/runtime label, such as `c`, `python`, or `fortran`.
- `rank`: MPI/HPC rank. A null metadata pointer defaults to `0`. The Fortran and Python helpers use `-1` when rank is unavailable. The C ABI forwards an explicitly supplied value unchanged.

Pointer fields may be null. Non-null pointer fields must point to null-terminated strings that remain valid for the duration of the call.

### Function Reference

#### `owplog_logger_log`

```c
void owplog_logger_log(
    int level,
    const char* logger_name,
    const char* message
);
```

Submits a simple record.

Null behavior:

- A null or empty `logger_name` uses `owplog.c`.
- `message == NULL` uses an empty message.

#### `owplog_logger_log_ex`

```c
void owplog_logger_log_ex(
    int level,
    const char* logger_name,
    const char* message,
    const owplog_log_meta* meta
);
```

Submits a record with optional metadata.

`meta` may be null. Individual pointer fields inside `meta` may also be null.

#### `owplog_logger_log_full`

```c
void owplog_logger_log_full(
    int level,
    const char* logger_name,
    const char* message,
    const char* language,
    const char* filename,
    int line_number,
    const char* function_name,
    int rank
);
```

Submits metadata as individual arguments. Pass valid null-terminated strings
for `language`, `filename`, and `function_name`. Empty strings represent
unavailable details. Logger name and message follow the same defaults as
`owplog_logger_log`.

### Fallback Behavior

The C ABI checks whether the upstream global logger has configured handlers.

If handlers exist:

- The record is forwarded to the shared `owplog::core::LogBus`.
- Metadata is preserved.
- The active C++ formatter, filters, and handlers decide final output.

If handlers do not exist:

- The record is written directly to stdout or stderr.
- `ERROR` and `CRITICAL` go to stderr.
- `TRACE` through `WARNING` go to stdout.
- Structured metadata is not rendered by the fallback path.

### C Convenience Macros

`include/owplog/c_api.h` includes simple C macros:

```c
LOG_INFO("message");
LOG_WARNING("message");
LOG_ERROR("message");
LOG_DEBUG("message");
LOG_NAMED_INFO("component.name", "message");
```

These macros attach C source metadata using `__FILE__`, `__LINE__`, and `__func__`.

### Python Binding Notes

A complete low-level `ctypes` wrapper needs to define the metadata struct and function signatures:

```python
import ctypes

class OwplogLogMeta(ctypes.Structure):
    _fields_ = [
        ("file", ctypes.c_char_p),
        ("line", ctypes.c_int),
        ("function", ctypes.c_char_p),
        ("language", ctypes.c_char_p),
        ("rank", ctypes.c_int),
    ]

lib.owplog_logger_log_ex.argtypes = [
    ctypes.c_int,
    ctypes.c_char_p,
    ctypes.c_char_p,
    ctypes.POINTER(OwplogLogMeta),
]
lib.owplog_logger_log_ex.restype = None
```

Keep encoded byte strings alive until the call returns. A short synchronous call like this is fine:

```python
meta = OwplogLogMeta(b"app.py", 42, b"worker", b"python", -1)
lib.owplog_logger_log_ex(20, b"py.worker", b"message", ctypes.byref(meta))
```

### Fortran Binding Notes

When calling C directly from Fortran:

- Use `bind(C, name="...")`.
- Use `integer(c_int), value` for `int` values passed by value.
- Pass C strings as `character(kind=c_char), dimension(*)`.
- Null-terminate strings with `// c_null_char`.

For metadata-heavy calls, prefer `interop/fortran/owplog_logger_mod.f90`, because it handles C string preparation and optional metadata fields for you.

### Threading Notes

The C ABI functions are intended to be callable from multiple producer threads. The C++ logger queues records asynchronously when the upstream logger path is active.

Callers should still avoid logging while holding locks that are also needed by shutdown, plugin unload, or language-runtime finalization paths.

### Lifecycle Notes

The host application owns logger lifecycle.

Foreign-language code should not assume it can flush or shut down the logger through the C ABI. If a plugin or script needs a flush point, expose that through the host application's own lifecycle, not through this constrained ABI.
