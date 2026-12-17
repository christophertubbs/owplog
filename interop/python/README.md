# owplog Python package

The `owplog` wheel contains the Python wrappers for standard `logging` and
direct C ABI calls via `ctypes`. It requires Python 3.9 or later and has no
required Python runtime dependencies. Supply `libowplog_c.so` and its native
dependencies separately on each Linux system where you use the package.

## Install and use

Install the wheel supplied by your build/release process:

```bash
python -m pip install /path/to/owplog-0.1.0-py3-none-any.whl
export OWPLOG_LIBRARY_PATH=/opt/owplog/lib
```

Set `OWPLOG_LIBRARY_PATH` to the directory containing `libowplog_c.so` before
constructing a handler or API client. To build the library, follow the
[C API interop guide](../../docs/C_API_INTEROP_GUIDE.md#build).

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

Attach a handler once during application setup, rather than once per message.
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

The C ABI currently submits messages; it does not configure the native logger's
handlers, files, or lifecycle. The native core normally starts with a default console handler. If the core
has no handlers, the fallback prints severity, logger name, and message to
stdout or stderr.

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
python -m pip install 'setuptools>=77' build
python -m build --wheel --no-isolation --outdir build/python-wheel/dist interop/python
```

In a configured CMake build with `OWPLOG_BUILD_PYTHON_WHEEL=ON`, build the same
wheel with `cmake --build <build-dir> --target owplog_python_wheel`. It is also
built by the default build when the option is enabled. CMake writes the wheel to
`<build-dir>/python-wheel/<config>/dist/`, where `<config>` is empty if no build
configuration was selected. Use `Python3_EXECUTABLE` to select the environment
with the build tools. Distribute the `py3-none-any` wheel by its full filename
if the output directory also contains older platform-specific wheels.

## Advanced native-host and HPC use

In an embedded Python application, use the **same native library instance as the
host** when you need the host's configured logger. Before constructing any
handlers, select the host's exact
library with `OwplogHandler(explicit_path="/absolute/path/libowplog_c.so")`.
Other existing options are `library_path` (directory), `build_dir` (build tree),
and `OWPLOG_LIBRARY_PATH` / `OWPLOG_BUILD_DIRECTORY` (directory overrides).

The API singleton uses the first library selected for the process. Later
handler construction does not replace it. The library must implement the C ABI
expected by this package and have loadable dependencies.

If `mpi4py` is already installed, the current wrapper imports it and obtains the
rank from `MPI.COMM_WORLD`; importing it can initialize MPI. Otherwise rank is
`0`. MPI-enabled deployments
should supply their environment's approved MPI/mpi4py pairing.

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
