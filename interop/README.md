# OWPLog language bindings

The C interface lets components in several languages submit messages to the same
OWPLog core. Each message carries a severity and a logical logger name, such as
`solver.fortran`. The extended call also accepts source, language, and rank
metadata. The C++ host configures where records go and shuts logging down. If
there are no configured handlers, the C interface writes directly to stdout or
stderr.

| If you’re calling from | How to get started |
| --- | --- |
| C or C++ using the C interface | Include [owplog/c_api.h](../include/owplog/c_api.h) and link to `OWPLOG::owplog_c` in the same CMake project or link to a separately built `libowplog_c.so`. See the [C API interop guide](../docs/C_API_INTEROP_GUIDE.md). |
| Python | Install the pure-Python wheel, supply `libowplog_c.so` separately, and use `OwplogHandler` with standard `logging` or `OWPLogAPI` for direct calls. See the [Python guide](python/README.md). |
| Fortran | Link to `OWPLOG::fortran` in the same CMake project or use the built module and archive from a separate project. Import `owplog_logger_mod` to call the wrappers. See the [Fortran build and linking guide](fortran/README.md). |

For the native C++ API and instructions for placing the libraries and headers,
see the [repository README](../README.md). For a working host with components
in all four languages, see the [cross-language example](../examples/e2e/README.md).
