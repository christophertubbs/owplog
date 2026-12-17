# owplog Interop Helpers

| Language | Entry point |
| --- | --- |
| C and C++ | Include [`owplog/c_api.h`](../include/owplog/c_api.h) and link to `OWPLOG::owplog_c` or `libowplog_c.so`. |
| Python | Install the [`owplog` wheel](python/README.md), supply `libowplog_c.so` separately, and use `OwplogHandler` with standard `logging` or `OWPLogAPI` for direct submission. |
| Fortran | Link to `OWPLOG::fortran` and import [`owplog_logger_mod`](fortran/owplog_logger_mod.f90) for `ISO_C_BINDING` helpers. |

Pass a logical logger name with each message. The C ABI supports optional
source, language, and rank metadata. The native host owns logging configuration
and shutdown. When the core has no handlers, the C ABI writes directly to
stdout or stderr. See the [C API interop guide](../docs/C_API_INTEROP_GUIDE.md)
for signatures and language examples.
