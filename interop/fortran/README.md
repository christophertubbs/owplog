# Use OWPLog from Fortran

Use this binding when a Fortran program or component needs to send messages to
OWPLog. Your code calls ordinary Fortran routines. They prepare the strings
and optional metadata, then call the same C interface used by the Python and C
clients. In a mixed-language application, the C++ host configures logging and
shuts it down. A standalone Fortran program can also emit messages. When the C
interface finds no configured handlers, it prints directly to stdout or stderr.

## Build the binding

You’ll need a Fortran compiler alongside the C and C++ toolchain and Boost.JSON
used for the [native build](../../README.md#build-the-native-libraries). From
the repository root, run:

```bash
# Generated example: requires further review.
cmake --preset fortran -DOWPLOG_BUILD_PYTHON_WHEEL=OFF
cmake --build --preset fortran --parallel
```

CMake looks for a Fortran compiler when `OWPLOG_BUILD_FORTRAN=ON`. If it cannot
find one, it skips the binding target. Set `CMAKE_Fortran_COMPILER` when first
configuring the build directory if you need to select a particular compiler.

| File | What it does |
| --- | --- |
| `build/fortran/interop/fortran/modules/owplog_logger_mod.mod` | The compiler-generated interface for `use owplog_logger_mod`. Think of it as a compiled header. The compiler reads it when compiling your source. Build and consume it with a compatible Fortran compiler and version. |
| `build/fortran/interop/fortran/libowplog_fortran.a` | The static archive containing the Fortran wrapper code. The linker copies the required objects into your program. |
| `build/fortran/libowplog_c.so` | The shared library that implements the C interface. The Fortran archive calls into it, so the linker and the runtime loader must be able to find it. |
| [owplog_macros.inc](owplog_macros.inc) | An optional source include that expands logging calls with the source file and line. Keep it available at compile time if you use the macros. |

You can use the files from the build tree or copy them into a prefix of your
choice. A typical layout puts the `.mod` file and optional `.inc` file in
`include/`, and the `.a` and `.so` libraries in `lib/`. Use the appropriate
include and library paths for that prefix when compiling your program.

## Write a first message

Save this as `demo.f90`. The `use` line imports the logging routine and level
constant. The logger name identifies your component and can match a named
logger in the host configuration.

```fortran
! Generated example: requires further review.
program demo
  use owplog_logger_mod, only: owplog_log, OWPLOG_LOG_INFO
  implicit none

  call owplog_log(OWPLOG_LOG_INFO, "fortran.solver", "Solver ready")
end program demo
```

## Link the program

### Within the same CMake project

Enable Fortran in your project and add the OWPLog checkout as a subdirectory.
With `OWPLOG_BUILD_FORTRAN=ON`, link your target to `OWPLOG::fortran`. The target
supplies the generated module path, the optional macro include path, and the
native link dependency.

```cmake
# Generated example: requires further review.
cmake_minimum_required(VERSION 3.20)
project(fortran_demo LANGUAGES C CXX Fortran)

add_subdirectory(owplog)
add_executable(fortran_demo demo.f90)
target_link_libraries(fortran_demo PRIVATE OWPLOG::fortran)
```

Here, `owplog/` is a checkout beside your own `CMakeLists.txt`. For a small
consumer build, configure with `OWPLOG_BUILD_TESTS=OFF`,
`OWPLOG_BUILD_E2E_EXAMPLES=OFF`, and `OWPLOG_BUILD_PYTHON_WHEEL=OFF`. Provide
`CMAKE_PREFIX_PATH` if CMake needs help finding Boost.JSON.

### From a separate build or install directory

This GNU Fortran example builds `demo.f90` using the files from the shared
preset. Run it from the repository root with `demo.f90` in that directory.

```bash
# Generated example: requires further review.
owplog_build="$PWD/build/fortran"
fortran_binding="$owplog_build/interop/fortran"
gfortran -I"$fortran_binding/modules" demo.f90 \
    "$fortran_binding/libowplog_fortran.a" -L"$owplog_build" -lowplog_c \
    -o fortran_demo
LD_LIBRARY_PATH="$owplog_build${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" ./fortran_demo
```

The `-I` flag locates the compile-time module. The archive supplies the wrapper
routines, and `-L` and `-lowplog_c` tell the linker where to find the shared C
interface. At runtime, make any shared dependencies of `libowplog_c.so`, such
as shared Boost libraries, available to the loader as well.

### Link against the static core

The `fortran-static` preset disables the shared C library and builds the same
Fortran archive against `libowplog.a`, which also defines the C interface.
Configure and build it with:

```bash
# Generated example: requires further review.
cmake --preset fortran-static -DOWPLOG_BUILD_PYTHON_WHEEL=OFF
cmake --build --preset fortran-static --parallel
```

When using `OWPLOG::fortran` in the same CMake project, configuring with
`OWPLOG_BUILD_SHARED_C_API=OFF` selects this link path. When linking manually,
put the Fortran archive first, then the core archive, then the native
dependencies. For GNU Fortran with a Boost installation that uses a separate
Boost.Container library, the command looks like this:

```bash
# Generated example: requires further review.
owplog_build="$PWD/build/fortran-static"
fortran_binding="$owplog_build/interop/fortran"
boost_prefix=/path/to/boost
gfortran -I"$fortran_binding/modules" demo.f90 \
    "$fortran_binding/libowplog_fortran.a" "$owplog_build/libowplog.a" \
    -L"$boost_prefix/lib" -lboost_json -lboost_container -lstdc++ -pthread \
    -o fortran_demo
```

The static preset embeds the OWPLog archives in your executable. If you link to
shared Boost or compiler runtime libraries, the loader still needs those
libraries when the program starts.

## What the source files do

| Source | Role |
| --- | --- |
| [owplog_logger_mod.f90](owplog_logger_mod.f90) | Defines the severity constants and wrapper routines. Fortran’s standard `ISO_C_BINDING` module supplies C-compatible integers, characters, and pointers. The `bind(C)` declarations describe the functions and metadata layout across the language boundary. |
| [owplog_macros.inc](owplog_macros.inc) | Defines `OWPLOG_LOG` and shortcuts such as `OWPLOG_INFO`. The preprocessor expands them into `owplog_log_ex` calls that supply file and line. |
| [CMakeLists.txt](CMakeLists.txt) | Builds the archive and publishes the module directory and native dependency through the `OWPLOG::fortran` target. |

Use `owplog_log` for everyday messages. It converts ordinary Fortran strings
to C strings by trimming trailing spaces and adding a terminating zero byte.
Use `owplog_log_ex` when you want to pass `file_name`, `line_no`,
`function_name`, or `rank_value` as optional named arguments. This wrapper sets
the language field to `fortran` and passes `-1` as the unspecified-rank marker
when the caller omits the rank. For line and rank values, use integers of kind
`c_int` from `ISO_C_BINDING`, such as `42_c_int`.

To use the macros, enable preprocessing for the calling source file. In CMake,
use `set_source_files_properties(demo_macros.f90 PROPERTIES Fortran_PREPROCESS ON)`.
With GNU Fortran, pass `-cpp`. Put the directory containing the include on the
compiler's include path. Import `owplog_log_ex`, the relevant level constants,
and `c_int`, and define a character constant named `owplog_source_file` in the
calling scope.

```fortran
! Generated example: requires further review.
#include "owplog_macros.inc"
program demo_macros
  use, intrinsic :: iso_c_binding, only: c_int
  use owplog_logger_mod, only: owplog_log_ex, OWPLOG_LOG_INFO
  implicit none
  character(len=*), parameter :: owplog_source_file = &
      __FILE__

  OWPLOG_INFO("fortran.solver", "Solver ready with source location")
end program demo_macros
```

Keep each macro invocation on one physical line. The expanded call must fit
your compiler’s free-form line limit, commonly 132 columns. Use a named string
for longer messages. For a mixed-language example with macros and explicit
metadata, see [example_fortran.f90](../../examples/e2e/example_fortran.f90).
