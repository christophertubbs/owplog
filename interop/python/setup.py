"""Generated code: requires further review.

Small setuptools build hooks for a prebuilt Linux C ABI library. Project
metadata belongs in pyproject.toml; this file only stages the native artifact
and prevents a platform-dependent wheel from being labelled pure Python.
"""

import os
from pathlib import Path
import shutil
import sys
from typing import List, Tuple

from setuptools import Distribution, setup
from setuptools.command.build_py import build_py
from setuptools.command.bdist_wheel import bdist_wheel


class BuildPythonWithNativeLibrary(build_py):
    """Copy the explicitly selected native library into the wheel build tree.

    Require an explicit artifact rather than guessing from a working directory:
    otherwise a release could silently contain an old or unrelated library.
    Transitive dependencies are bundled later by auditwheel, as documented in
    README.md. CMake remains responsible for native compilation.
    """

    def find_package_modules(
        self, package: str, package_dir: str
    ) -> List[Tuple[str, str, str]]:
        """Exclude this build script from the flat-layout runtime package."""
        return [
            module for module in super().find_package_modules(package, package_dir)
            if module[1] != "setup"
        ]

    def run(self) -> None:
        if sys.platform != "linux":
            raise RuntimeError("This wheel build currently supports Linux only")
        library_setting = os.environ.get("OWPLOG_NATIVE_LIBRARY")
        if not library_setting:
            raise RuntimeError(
                "Set OWPLOG_NATIVE_LIBRARY to the CMake-built libowplog_c.so; "
                "see README.md for native build and wheel repair instructions"
            )
        library_path = Path(library_setting).expanduser().resolve()
        if not library_path.is_file():
            raise RuntimeError(f"Native library does not exist: {library_path}")
        # Reject obvious configuration mistakes without loading untrusted code
        # or requiring the build interpreter to resolve native dependencies.
        with library_path.open("rb") as native_library:
            if native_library.read(4) != b"\x7fELF":
                raise RuntimeError(f"Expected a Linux ELF library: {library_path}")

        super().run()
        native_directory = Path(self.build_lib) / "owplog" / "lib"
        self.mkpath(str(native_directory))
        # Always overwrite a previous build's artifact, even if its timestamp
        # is newer. This matters when packaging several native builds in turn.
        shutil.copy2(library_path, native_directory / "libowplog_c.so")


class NativeWheel(bdist_wheel):
    """Use a platform tag while remaining independent of CPython's ABI.

    ctypes calls a C ABI; there is no Python extension module to tie this wheel
    to one CPython release. The platform tag still limits the OS/architecture.
    auditwheel validates and replaces that tag with an appropriate manylinux
    tag after repairing the native dependencies.
    """

    def finalize_options(self) -> None:
        super().finalize_options()
        self.root_is_pure = False

    def get_tag(self) -> Tuple[str, str, str]:
        platform_tag = super().get_tag()[2]
        return "py3", "none", platform_tag


class NativeDistribution(Distribution):
    """Install the library-bearing package into platlib rather than purelib.

    This flag controls installation layout as well as the wheel's metadata.
    There are no extension modules to compile: the library comes from CMake.
    """

    def has_ext_modules(self) -> bool:
        return True


setup(
    distclass=NativeDistribution,
    cmdclass={"build_py": BuildPythonWithNativeLibrary, "bdist_wheel": NativeWheel},
)
