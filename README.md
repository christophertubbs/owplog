<p align="center">
  <img src="docs/images/owplog-overview.svg" alt="OWPLog collects messages from C++, C, Python, and Fortran, including existing console output." width="960">
</p>

# OWPLog

OWPLog is a C++20 logging library for Linux applications that use C++, C,
Python, or Fortran. A C++ host can configure where messages from its components
go, how they’re formatted, and which levels to keep. For example, a Fortran
solver and a Python driver can use the same console and file logging rules.

You can start with the output your application already produces. The host can
capture the process’s stdout and stderr while still sending the text to its
original destination. Captured text also becomes log records, and the built-in
console handler skips those records by default to avoid printing them twice.
Use the logging APIs where you want richer details such as a logger name,
severity, source location, language, or process rank.

A background worker formats queued records and sends them to handlers. Call
`owplog::shutdown()` after your components finish logging so the worker can drain
the queue. See the [configuration guide](docs/CONFIGURATION_ENGINE.md) for
console and file output, filters, and formats.

## Build the native libraries

You’ll need a C compiler, a C++20-capable compiler, CMake 3.20 or later, Make, and
Boost with the Boost.JSON library. On RHEL 8 or Rocky Linux 8, use a newer
toolchain and a Boost installation that includes Boost.JSON.

From the repository root, build the C++ core and the shared C interface:

```bash
cmake --preset core-abi -DOWPLOG_BUILD_PYTHON_WHEEL=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build --preset core-abi --parallel
```

If CMake can’t find Boost, add `-DCMAKE_PREFIX_PATH=/path/to/boost` to the first
command. The preset writes both libraries under `build/core-abi/`.

| File | Use it for |
| --- | --- |
| `build/core-abi/libowplog.a` | Linking a C++ application that uses OWPLog’s native API |
| `build/core-abi/libowplog_c.so` | Linking a C client or loading the C interface from Python or Fortran |
| `include/owplog/` | Public headers, including `owplog.h` for C++ and `c_api.h` for C |

## Install or use the native libraries

You can link directly from the checkout. When you add OWPLog with
`add_subdirectory()`, use `OWPLOG::owplog` for the native C++ API or
`OWPLOG::owplog_c` for the shared C interface. The CMake targets carry their
include paths and link dependencies.

For a separate install, copy the headers and libraries you need into a prefix of
your choice. Here’s an example that needs no administrator access.

```bash
owplog_prefix="$HOME/.local/owplog"
mkdir -p "$owplog_prefix/include" "$owplog_prefix/lib"
cp -R include/owplog "$owplog_prefix/include/"
cp build/core-abi/libowplog.a build/core-abi/libowplog_c.so "$owplog_prefix/lib/"
```

Point your compiler at the prefix’s `include/` directory and your linker at its
`lib/` directory. If you link the static C++ archive manually, also link
Boost.JSON and its dependencies and enable thread support, typically with
`-pthread`.

For applications that use `libowplog_c.so`, make its directory and any shared
dependencies visible to the Linux loader. For a local run, you can set
`LD_LIBRARY_PATH="$owplog_prefix/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"`
before launching the application. See the
[C API interop guide](docs/C_API_INTEROP_GUIDE.md) for link commands and
examples.

## Try it in C++

Save this configuration as `logging.json` in the directory where you’ll run
your program. It sends log records to `application.log`.

```json
{
  "version": 1,
  "formatters": {
    "brief": {"name": "brief", "format": "%(levelname)s %(filename)s:%(lineno)d %(message)s"}
  },
  "handlers": {
    "file": {"name": "file", "class": "FileHandler", "formatter": "brief", "path": "./application.log"}
  },
  "root": {"handlers": ["file"]}
}
```

Load the configuration, log a message with its source location, and shut down.

```cpp
#include "owplog/owplog.h"

int main() {
    owplog::configureFromJSON(std::filesystem::path{"logging.json"});
    OWPLOG_LOG_INFO_MSG("Application ready");
    owplog::shutdown();
}
```

In a mixed-language application, the host owns logging configuration and
shutdown. Components can submit messages with the C API, Python’s
`OwplogHandler`, or Fortran’s `owplog_logger_mod`.

## Build and install the Python package

The Python wheel contains the wrappers for Python’s standard `logging` module
and direct C ABI calls. Install it in the Python environment that runs your
application, and supply `libowplog_c.so` separately.

Run these commands from the repository root in a Python 3.9 or newer environment.

```bash
python -m pip install 'setuptools>=77' build
python -m build --wheel --no-isolation --outdir build/python-wheel/dist interop/python
python -m pip install build/python-wheel/dist/owplog-0.1.0-py3-none-any.whl
export OWPLOG_LIBRARY_PATH="$PWD/build/core-abi"
```

`OWPLOG_LIBRARY_PATH` takes the **directory** containing `libowplog_c.so`. If you
copied the library to a separate prefix, point it at that prefix’s `lib/`
directory. See the [Python guide](interop/python/README.md) for an
`OwplogHandler` example and the optional CMake wheel target.

## Add Fortran or run the examples

For Fortran bindings, use a Fortran compiler and run
`cmake --preset fortran -DOWPLOG_BUILD_PYTHON_WHEEL=OFF` followed by
`cmake --build --preset fortran`. The build puts
`libowplog_fortran.a` in `build/fortran/interop/fortran/` and the compiler-generated
module in its `modules/` subdirectory. If you copy these files to an install
prefix, place the archive in `lib/` and the module in `include/`. Use a compatible
Fortran compiler and link the shared C library too. When building in the same
CMake project, `OWPLOG::fortran` supplies those paths and the link dependency.

The [cross-language example](examples/e2e/README.md) shows how to connect all four
languages and capture ordinary printed output. For a full developer setup,
[environment.yml](environment.yml) lists the tools used by CI, including
GoogleTest, Python, and pybind11.

To build and run the unit tests on their own, configure with
`cmake --preset tests -DOWPLOG_BUILD_PYTHON_WHEEL=OFF`, then run
`cmake --build --preset tests` and `ctest --preset tests`. CMake uses a local
GoogleTest installation if available and fetches GoogleTest otherwise.

For more detail, see the [architecture guide](docs/ARCHITECTURE.md) or the
[API documentation build guide](docs/DOCUMENTATION.md).
