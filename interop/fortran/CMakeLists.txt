# Generated code: requires further review.
# The parent project must enable Fortran before adding this directory.
# Consumers link OWPLOG::fortran and import the module with
# "use owplog_logger_mod". Macros remain source-level includes; they cannot
# be stored in a compiled Fortran module. Consumers using the macros must
# enable Fortran_PREPROCESS and include "owplog_macros.inc" themselves.
add_library(owplog_fortran STATIC
    owplog_logger_mod.f90
    owplog_macros.inc
)
add_library(OWPLOG::fortran ALIAS owplog_fortran)

# Treat the macro include as an associated header, never a compilation unit.
set_source_files_properties(owplog_macros.inc PROPERTIES HEADER_FILE_ONLY ON)

# Module files are compiler-specific build products. Keep them in this
# target's build directory rather than writing beside the source files.
set_target_properties(owplog_fortran PROPERTIES
    Fortran_MODULE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/modules"
)
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/modules")

# Publish both search paths: USE needs the generated .mod file, while
# #include needs the original macro include. Linking this target also gives
# CMake the dependency needed to build the module before its consumers.
target_include_directories(owplog_fortran PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/modules>"
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>"
)

# Both existing core targets provide the C ABI used by this module. Prefer
# the shared ABI when enabled; otherwise use the core static library.
# PUBLIC preserves the dependency when a consumer links this static archive.
if(TARGET owplog_c)
    target_link_libraries(owplog_fortran PUBLIC owplog_c)
else()
    target_link_libraries(owplog_fortran PUBLIC owplog)
endif()
