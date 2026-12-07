<!-- Generated documentation: requires further review. -->

# owplog Python package

This directory builds the `owplog` Python distribution. Its wheel contains the
Python wrappers and `owplog/lib/libowplog_c.so`. A repaired release wheel also
contains the native dependencies that may be redistributed, including shared
Boost libraries when the native build uses them. Python calls the C ABI through
the standard library's `ctypes`; there is no Python extension module or pybind11
dependency.

The packaging workflow currently supports Linux. Build a separate wheel for each
architecture. The wrapper requires Python 3.9 or later and has no required Python
runtime dependencies. Neither a compiler nor an existing owplog installation is
needed to **install a finished, repaired wheel**.

## Install and use

Install the wheel supplied by your build/release process:

```bash
python -m pip install /path/to/owplog-0.1.0-py3-none-manylinux_2_28_x86_64.whl
```

Use the actual filename produced by the repair step; it may contain several
compatible platform tags. No environment variables or native-library paths are
needed for ordinary use.

```python
# Generated example: requires further review.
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
# Generated example: requires further review.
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
# Generated example: requires further review.
import logging
from owplog import OWPLogAPI

OWPLogAPI.shared().log(logging.INFO, "my_model", "Ready")
```

The C ABI currently submits messages; it does not configure the native logger's
handlers, files, or lifecycle. In an ordinary Python process without native
configuration, owplog prints through its stdout/stderr fallback. Native source
metadata is forwarded when native handlers are configured. The fallback prints
severity, logger name, and message only.

## What each file does

| File | Purpose |
| --- | --- |
| `pyproject.toml` | Distribution metadata, Python requirement, setuptools build dependency, and mapping of this directory to the installed `owplog` package. |
| `setup.py` | Small build hooks that copy the selected C library into the wheel and select a platform-specific `py3-none` tag. It does not compile C++ or download native dependencies. |
| `__init__.py` | Public imports: `OwplogHandler` and `OWPLogAPI`. The shared library is loaded when a handler/client is constructed. |
| `owplog_api.py` | Shared-library discovery, `ctypes` signatures and metadata layout, UTF-8 conversion, thread locks, and the process-wide API client. |
| `owplog_logger.py` | Standard `logging.Handler` implementation; formats records and passes them to the API client. |
| `README.md` | Build, dependency bundling, installation, usage, and troubleshooting instructions. |

`owplog/lib/libowplog_c.so` exists in the built wheel, not in the source tree.
`auditwheel` adds its own adjacent dependency directory and rewrites native
loader paths during repair. The separate copies under `examples/e2e` are example
assets; this package builds from `interop/python` only.

## Build prerequisites

Use an approved Linux build environment for your target architecture with:

- Python 3.9+ with pip and virtual-environment support.
- CMake 3.20+, a C compiler, a C++20-capable C++ compiler, and make or Ninja.
- An approved Boost installation containing Boost.JSON and its dependencies.
  The base RHEL 8 Boost package does not provide Boost.JSON; supply a suitable
  approved installation explicitly with `CMAKE_PREFIX_PATH` or `Boost_DIR`.
- Build-only Python tools: `setuptools>=77`, `build`, `auditwheel`, and
  `patchelf` (or an approved system installation of patchelf).

These packaging tools add no Python runtime dependencies to owplog. Setuptools
builds the wheel, `build` invokes the standard build backend, and auditwheel plus
patchelf inspect and bundle native dependencies. Use approved package indexes or
an internal wheelhouse for these tools as required by your environment.

For a RHEL/Rocky 8+ baseline, build **owplog and all bundled dependencies** in a
compatible environment, such as an approved manylinux_2_28 build image. RHEL 8's
default compiler is insufficient for this project's C++20 requirement; use an
approved newer toolchain. Merely applying an older platform tag cannot make a
binary built against newer glibc or C++ runtime symbols compatible. Repair must
succeed for the requested baseline.

The package version in `pyproject.toml` should be kept in sync with the native
project release. Before redistribution, account for the licenses/notices of
owplog and every bundled dependency; this directory does not supply a project
license or automatically assemble third-party notices.

## Build a wheel

Run the following from the **repository root**. Choose your approved compiler
and Boost prefix rather than relying on unrelated activated environments.
The examples use `/tmp` for temporary build tools and environments; substitute
an executable, writable workspace if `/tmp` is mounted with `noexec`. Native
libraries also need an executable filesystem to be mapped by the loader.

```bash
# Generated build example: requires further review.
python3 -m venv /tmp/owplog-wheel-tools
. /tmp/owplog-wheel-tools/bin/activate
python -m pip install 'setuptools>=77' build auditwheel patchelf

cmake -S . -B build-python-wheel \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER=/path/to/approved/cc \
    -DCMAKE_CXX_COMPILER=/path/to/approved/c++ \
    -DCMAKE_PREFIX_PATH=/path/to/approved/boost \
    -DOWPLOG_BUILD_SHARED_C_API=ON \
    -DOWPLOG_BUILD_TESTS=OFF \
    -DOWPLOG_BUILD_E2E_EXAMPLES=OFF \
    -DOWPLOG_BUILD_FORTRAN=OFF
cmake --build build-python-wheel --target owplog_c --parallel

OWPLOG_NATIVE_LIBRARY="$PWD/build-python-wheel/libowplog_c.so" \
    python -m build --wheel --no-isolation \
    --outdir /tmp/owplog-wheel-raw interop/python
```

`OWPLOG_NATIVE_LIBRARY` is a **build-time file path**, deliberately required to
prevent silently selecting an unrelated native build. For a multi-configuration
generator, supply its actual artifact path (for example `Release/libowplog_c.so`)
and build with `--config Release`. The artifact must match the build host's OS
and architecture; cross-compilation is not handled by this packaging workflow.

`--no-isolation` uses the tools explicitly installed in the build environment.
Without it, the frontend creates an isolated environment and installs the declared
build requirements. Use `--wheel`: the default `python -m build` also creates an
sdist, which does not carry the repository's C++ source or the prebuilt library.
An sdist build still requires an independently built `OWPLOG_NATIVE_LIBRARY`.
Editable installs are not the deployment path; verify the actual wheel.

## Bundle native dependencies and validate portability

The raw wheel includes `libowplog_c.so`, but that alone does not make it portable.
For example, shared Boost.JSON and Boost.Container remain external until repair.
Inspect and repair the wheel:

```bash
# Generated build example: requires further review.
auditwheel show /tmp/owplog-wheel-raw/owplog-0.1.0-py3-none-linux_x86_64.whl

# Include any nonstandard directories needed to locate native dependencies.
LD_LIBRARY_PATH="/path/to/approved/boost/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
    auditwheel repair --plat manylinux_2_28_x86_64 \
    --wheel-dir /tmp/owplog-wheel-release \
    /tmp/owplog-wheel-raw/owplog-0.1.0-py3-none-linux_x86_64.whl

auditwheel show /tmp/owplog-wheel-release/*.whl
```

Replace `x86_64` with the actual architecture and use the real raw-wheel filename.
Distribute the **repaired** wheel. Do not manually rename platform tags or ship
the raw wheel on the assumption that Boost is installed on consumer machines.
Auditwheel bundles eligible external dependencies and adjusts loader paths; core
system libraries such as glibc remain system requirements. It rejects binaries
whose required symbols exceed the requested compatibility baseline. See the
[auditwheel documentation](https://github.com/pypa/auditwheel).

Test installation outside the repository and without library-path overrides:

```bash
# Generated verification example: requires further review.
python3 -m venv /tmp/owplog-wheel-consumer
/tmp/owplog-wheel-consumer/bin/python -m pip install \
    /tmp/owplog-wheel-release/*.whl
cd /tmp
env -u OWPLOG_LIBRARY_PATH -u OWPLOG_BUILD_DIRECTORY -u LD_LIBRARY_PATH \
    /tmp/owplog-wheel-consumer/bin/python -c \
    'import logging; from owplog import OwplogHandler; logging.basicConfig(level=logging.INFO, handlers=[OwplogHandler()]); logging.info("wheel smoke test: %s", "OK")'
```

Also run this smoke test on the oldest supported RHEL/Rocky environment, each
supported architecture, and the Python versions you intend to support. The wheel
uses `py3-none` because ctypes has no CPython-specific extension ABI; native OS
and architecture compatibility still matter.

## Advanced native-host and HPC use

The wheel normally finds its bundled library automatically. In an embedded
Python application, use the **same native library instance as the host** when
you need the host's configured logger. A private bundled copy can have separate
native logging state. Before constructing any handlers, select the host's exact
library with `OwplogHandler(explicit_path="/absolute/path/libowplog_c.so")`.
Other existing options are `library_path` (directory), `build_dir` (build tree),
and `OWPLOG_LIBRARY_PATH` / `OWPLOG_BUILD_DIRECTORY` (directory overrides).
Explicit paths and overrides take priority over the bundled copy.

The API singleton uses the first library selected for the process. Later
handler construction does not replace it. The library must implement the C ABI
expected by this package and have loadable dependencies.

If `mpi4py` is already installed, the current wrapper imports it and obtains the
rank from `MPI.COMM_WORLD`; importing it can initialize MPI. Otherwise rank is
`-1`. MPI and mpi4py are neither required nor bundled. MPI-enabled deployments
should supply their environment's approved MPI/mpi4py pairing.

## Troubleshooting

- **Missing `OWPLOG_NATIVE_LIBRARY` during build:** build `owplog_c` with CMake
  and pass its full file path to the wheel-build command.
- **Missing Boost or other `.so` on import:** verify that you installed the
  repaired wheel. If repair cannot locate a dependency, supply its approved
  directory during repair and rebuild the release wheel.
- **GLIBC/GLIBCXX version errors or auditwheel compatibility failure:** rebuild
  the native library and its dependencies with a compatible baseline/toolchain.
- **No messages:** check both logger and handler levels. Set `propagate=False`
  when attaching a handler to a named logger if a root handler would duplicate
  the same record.
- **Messages reach fallback instead of native handlers:** confirm that the host
  has configured logging and that Python loaded the host's library instance.

The build hooks use the documented setuptools command customization mechanism;
see [setuptools customization](https://setuptools.pypa.io/en/latest/userguide/extension.html).
