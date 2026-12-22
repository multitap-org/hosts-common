# hosts-common

Files (`host_fs`), logging (`host_log`), the settings file format
(`settings_file`), UTF-8 (`host_utf8`), the tests' shared check (`testing/test_check.h`), shared-library loading (`dynamic_library`), and the
project's CMake helpers (`cmake/multitap.cmake`). Used by every library and
frontend. No SDL, no GUI.

A library: it doesn't build on its own. A frontend (piccolo, piccoletto, piccolino,
libretro-test-frontend) adds it as a submodule and `add_subdirectory`s it before the other
libraries.

MIT License (see LICENSE).
