# owplog Python package

The `owplog` wheel contains the Python wrappers for standard `logging` and
direct C ABI calls via `ctypes`. It requires Python 3.9 or later and has no
required Python runtime dependencies. Supply `libowplog_c.so` and its native
dependencies separately on each Linux system where you use the package.

## Install and use

Install the wheel in the Python environment that will run your application.
In this example, the separately built `libowplog_c.so` is in `/opt/owplog/lib`.

```bash
# Generated example: requires further review.
python -m pip install /path/to/owplog-0.1.0-py3-none-any.whl
export OWPLOG_LIBRARY_PATH=/opt/owplog/lib
```

Set `OWPLOG_LIBRARY_PATH` to the library's directory before constructing a
handler or API client. If you build with the `core-abi` preset, you can use
the checkout's `build/core-abi/` directory directly. The system loader also
needs access to the library's native dependencies. See the
[C API build instructions](../../docs/C_API_INTEROP_GUIDE.md#build).

```python
import logging
from owplog import OwplogHandler

logger = logging.getLogger("my_model")
logger.setLevel(logging.INFO)
logger.propagate = False
logger.addHandler(OwplogHandler())
logger.info("Processed %s basins", 12)

try:
    raise ValueError("example diagnostic")
except ValueError:
    logger.exception("Model step failed")
```

Attach the handler during application setup and reuse it for subsequent messages.
The handler applies its formatter and forwards the formatted text, severity,
logger name, source filename, line, function, language, and rank through the C
ABI. Custom formatters are supported with `handler.setFormatter(...)`.

The standard logging configuration API also works:

```python
import logging.config

logging.config.dictConfig({
    "version": 1,
    "handlers": {"owplog": {"class": "owplog.OwplogHandler"}},
    "root": {"level": "INFO", "handlers": ["owplog"]},
})
logging.getLogger("my_model").info("Ready")
```

For direct submission, use the lower-level wrapper:

```python
import logging
from owplog import OWPLogAPI

OWPLogAPI.shared().log(logging.INFO, "my_model", "Ready")
```

The Python logging setup controls which records the handler forwards. A C++
host controls native destinations, filters, formatting, and shutdown. In a
standalone Python process, the C ABI prints severity, logger name, and message
to stdout or stderr when there are no configured native handlers.

## What each file does

| File | Purpose |
| --- | --- |
| `pyproject.toml` | Distribution metadata, Python requirement, setuptools build dependency, and mapping of this directory to the installed `owplog` package. |
| `__init__.py` | Public imports: `OwplogHandler` and `OWPLogAPI`. The shared library is loaded when a handler/client is constructed. |
| `owplog_api.py` | Shared-library discovery, `ctypes` signatures and metadata layout, UTF-8 conversion, thread locks, and the process-wide API client. |
| `owplog_logger.py` | Standard `logging.Handler` implementation; formats records and passes them to the API client. |
| `README.md` | Build, installation, usage, and troubleshooting instructions. |

## Build a wheel

Run the following from the repository root in a Python 3.9+ environment. Use an
approved package index or internal wheelhouse for the build tools.

```bash
# Generated example: requires further review.
python -m pip install 'setuptools>=77' build
python -m build --wheel --no-isolation --outdir build/python-wheel/dist interop/python
```

In a configured CMake build with `OWPLOG_BUILD_PYTHON_WHEEL=ON`, build the same
wheel with `cmake --build <build-dir> --target owplog_python_wheel`. The default
build also includes the wheel when this option is enabled. CMake writes it to
`<build-dir>/python-wheel/<config>/dist/`, where `<config>` is empty if no build
configuration was selected. Use `Python3_EXECUTABLE` to select the environment
with the build tools. Distribute the `py3-none-any` wheel by its full filename
if the output directory also contains older platform-specific wheels.

## Advanced native-host and HPC use

In an embedded Python application, use the **same native library instance as the
host** to reach the host's configured logger. When constructing the first
handler, you can select the exact library with
`OwplogHandler(explicit_path="/absolute/path/libowplog_c.so")`. To search by
directory, pass `library_path` or `build_dir`, or set `OWPLOG_LIBRARY_PATH` or
`OWPLOG_BUILD_DIRECTORY`. For direct API use, the exact path argument to
`OWPLogAPI.shared()` is named `explicit_library_path`.

`OwplogHandler` and `OWPLogAPI.shared()` reuse the process-wide client after it
first loads the library. Choose the library before either entry point is used.

If `mpi4py` can be imported, the wrapper reads rank from `MPI.COMM_WORLD`.
Importing it can initialize MPI. If the import raises `ImportError`, the
wrapper uses rank `0`. MPI-enabled deployments should supply their
environment's approved MPI/mpi4py pairing.

## Troubleshooting

- **Cannot find `libowplog_c.so`:** set `OWPLOG_LIBRARY_PATH` to the directory
  containing the external library or pass its absolute path as `explicit_path`.
- **Missing Boost or another `.so` when creating a handler:** make the library's
  native dependencies available to the system dynamic loader.
- **GLIBC/GLIBCXX version errors:** rebuild
  the native library and its dependencies with a compatible baseline/toolchain.
- **No messages:** check both logger and handler levels. Set `propagate=False`
  when attaching a handler to a named logger if a root handler would duplicate
  the same record.
- **Messages reach fallback instead of native handlers:** confirm that the host
  has configured logging and that Python loaded the host's library instance.
