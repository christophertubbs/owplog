# End-to-End Cross-Language Example

This example is a stress-oriented mixed-language logging run. The point is not only to show that one message can cross the boundary, but to exercise `owplog` under noisy, concurrent, and uneven workloads from several runtimes.

The native C++ program configures `owplog` once, then schedules repeated jobs from:

- C++ code in `cpp_component.cpp`
- C code in `c_component.c`
- Fortran code in `example_fortran.f90`, when a Fortran compiler is available
- Embedded Python code in `python_consumer.py`, when Python embedding and `pybind11` are available

## Target

The CMake target is:

```text
owplog_example
```

The entrypoint is:

```text
examples/e2e/main.cpp
```

## Build

From the repository root:

```bash
cmake --preset e2e
cmake --build --preset e2e
```

In CLion, reload the CMake project and build `owplog_example`.

The e2e CMake file tries to discover Python and `pybind11` with as little command-line setup as possible. If Python embedding is not available, the native target still builds and runs without the Python component.

## Optional Dependencies

Fortran is enabled when `OWPLOG_BUILD_FORTRAN=ON` and CMake finds a Fortran compiler.

Python embedding is enabled when CMake finds:

- Python interpreter
- Python development embed libraries/headers
- `pybind11`
- The `owplog_c` shared library target

When Python or Fortran support is unavailable, the executable prints an informational skip message and continues.

## Run

From the repository root, run the executable built by the `e2e` preset:

```bash
./build/e2e/examples/e2e/owplog_example
```

The executable reads `log_config.json` from its working directory.

## Logging Behavior

The driver calls `owplog::configureFromJSON` with the repository's
[`log_config.json`](../../log_config.json). The sample configuration sends
`INFO` and above to the console and `TRACE` and above to
`./End2End.log`. Its formatter includes the timestamp, elapsed time, level,
logger name, source location, and message. Edit the JSON to change destinations,
thresholds, or formatting. See the
[configuration guide](../../docs/CONFIGURATION_ENGINE.md) for supported options.

## What The Test Exercises

The run intentionally mixes fast and slow producers:

- C and C++ jobs finish quickly.
- Fortran jobs emit repeated structured records from a fake model workload.
- Python jobs are slower because embedded Python execution is serialized by the Python GIL.
- Jobs are duplicated and shuffled before scheduling so language boundaries interleave instead of running in a neat fixed order.

This helps expose issues in:

- asynchronous logger queue behavior
- stdio capture
- source/rank/language metadata propagation
- C ABI fallback and forwarding paths
- Python GIL ownership and interpreter lifetime
- mixed-language shutdown ordering

## Files

- `main.cpp`: native driver, logger setup, job scheduling, Python embedding
- `threadpool.cpp`: small local thread pool used by the e2e driver
- `c_component.c`: C producer using the C ABI
- `cpp_component.cpp`: C++ producer using the logger API
- `example_fortran.f90`: Fortran producer using `interop/fortran/owplog_logger_mod.f90`
- `python_consumer.py`: Python workload using the local Python logging bridge
- `owplog_api.py`: Python `ctypes` wrapper for the C ABI
- `owplog_logger.py`: Python `logging.Handler` integration
- `CMakeLists.txt`: target and optional dependency discovery

## Troubleshooting

If the run appears idle after the fast jobs complete, check Python GIL ownership first. The main thread must not hold the GIL while worker threads are waiting to run Python jobs.

If no Python logs appear, confirm that:

- `OWPLOG_E2E_HAVE_PYTHON_EMBED` is defined for the target
- `pybind11_FOUND` is true during CMake configure
- `Python3_Development.Embed_FOUND` is true during CMake configure
- The example's Python scripts were copied next to `owplog_example`
- the Python logging handler can load `libowplog_c.so`

If Fortran is skipped, check whether CMake found a Fortran compiler.

If output goes to stdout/stderr instead of the configured file/console formatter, the C ABI fallback path may be active because the global logger did not have handlers when the foreign-language component logged.
