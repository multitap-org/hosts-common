# hosts-common

What every library and frontend uses. No SDL, no GUI.

- `host_fs`: files and folders
- `host_log`: logging
- `host_hash.h`: a 64-bit hash (FNV-1a) for summaries and cache keys
- `host_name`: the machine's own name
- `host_utf8`: UTF-8
- `host_hex`: bytes as hex text and back
- `settings_file`: the settings file format
- `dynamic_library`: shared-library loading
- `testing/test_check.h`: the tests' shared check
- `cmake/multitap.cmake`: the project's CMake helpers
- `cmake/copy_presets.cmake`: copies the curated shader presets beside a program
- `tools/make_app_icon.py`: embeds a program's icon PNGs into it

A library: it doesn't build on its own. A frontend (piccolo, piccoletto, piccolino,
libretro-test-frontend) adds it as a submodule and `add_subdirectory`s it before the other
libraries.

MIT License (see LICENSE).
