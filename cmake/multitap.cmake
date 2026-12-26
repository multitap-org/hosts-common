# multitap's CMake helpers, shared by every library and frontend of the
# project (hosts-common, host-libretro, frontends-common, frontend-libretro,
# piccolo, piccoletto, piccolino, libretro-test-frontend). hosts-common's CMakeLists.txt includes
# this file, so a frontend gets them once it adds hosts-common, its first
# library. They read the frontend's options:
#   MULTITAP_WARNINGS_AS_ERRORS  warnings in our code are errors
#   MULTITAP_SANITIZE            our code with ASan + UBSan
# A library checks what it needs from the frontend with multitap_require().

include_guard(GLOBAL)

# The script that copies a shader presets folder (copy_presets.cmake, next to
# this file): run it with `cmake -DSOURCE=<folder> -DDESTINATION=<folder> -P`.
# A cache entry, so the app's own CMakeLists sees it too: this file is
# included from hosts-common's folder, whose plain variables stay there.
set(MULTITAP_COPY_PRESETS_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/copy_presets.cmake" CACHE INTERNAL
    "copy_presets.cmake, for apps' install steps")

# Stops with a clear message if the frontend didn't provide one of the targets
# (or, for names starting with "VAR:", the variable) a library needs.
function(multitap_require library)
    foreach(need IN LISTS ARGN)
        if(need MATCHES "^VAR:(.*)$")
            if(NOT DEFINED ${CMAKE_MATCH_1} OR "${${CMAKE_MATCH_1}}" STREQUAL "")
                message(FATAL_ERROR "${library} needs the frontend to set ${CMAKE_MATCH_1} before adding it")
            endif()
        elseif(NOT TARGET ${need})
            message(FATAL_ERROR "${library} needs the target ${need}: the frontend must add it (or the library that makes it) first")
        endif()
    endforeach()
endfunction()

# ---------------------------------------------------------------------------
# Flags for OUR code only. Apply with: multitap_set_project_flags(<target>)
# ---------------------------------------------------------------------------
function(multitap_set_project_flags target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
        if(MULTITAP_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE
            -Wall -Wextra -Wpedantic
            -Wconversion -Wsign-conversion -Wshadow
            -Wold-style-cast -Wcast-qual -Wnull-dereference
            # Designated initializers leave unnamed fields zeroed on purpose.
            -Wno-missing-field-initializers
            -fno-exceptions -fno-rtti
        )
        if(MULTITAP_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
        if(MULTITAP_SANITIZE)
            target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_options(${target} PRIVATE -fsanitize=address,undefined)
        endif()
    endif()
endfunction()

# Copies `target`'s file into `directory` after every build. Written to a
# temporary name first, then renamed over the old one: a program or core that
# is running keeps its old copy (overwriting a running executable fails, and
# overwriting a loaded .so in place can crash the program using it).
# An optional third argument names the copy step, for copying one target to
# several folders.
function(multitap_copy_after_build target directory)
    if(NOT directory)
        return()
    endif()
    set(step_name "copy_${target}")
    if(ARGC GREATER 2)
        set(step_name "copy_${target}_${ARGV2}")
    endif()
    add_custom_target(${step_name} ALL
        COMMAND ${CMAKE_COMMAND} -E make_directory "${directory}"
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:${target}> "${directory}/$<TARGET_FILE_NAME:${target}>.new"
        COMMAND ${CMAKE_COMMAND} -E rename "${directory}/$<TARGET_FILE_NAME:${target}>.new" "${directory}/$<TARGET_FILE_NAME:${target}>"
        DEPENDS ${target}
        COMMENT "Copying ${target} to ${directory}"
        VERBATIM)
endfunction()

# Version string of a component whose sources are in `source_dir`: `base` on
# main (or master) and on a commit that is exactly a tag (CI's release
# builds), `base-<branch>` on any other branch, `base-<commit>` when detached
# elsewhere, and `base` alone without git (a source tarball). CMake configures
# again when the branch changes, so the string follows it.
# A file `.multitap-version-suffix` in `source_dir` wins over all that:
# `base-<its first line>`. CI writes it for the signed builds of main
# (snapshot.<date>.<commit>, release.yml); a file because flatpak-builder
# passes no environment into its sandbox.
function(multitap_version out_var base source_dir)
    set(version "${base}")
    set(suffix_file "${source_dir}/.multitap-version-suffix")
    if(EXISTS "${suffix_file}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${suffix_file}")
        file(STRINGS "${suffix_file}" suffix LIMIT_COUNT 1)
        if(suffix)
            set(${out_var} "${base}-${suffix}" PARENT_SCOPE)
            return()
        endif()
    endif()
    find_package(Git QUIET)
    if(GIT_FOUND)
        execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${source_dir}" rev-parse --abbrev-ref HEAD
                        OUTPUT_VARIABLE branch OUTPUT_STRIP_TRAILING_WHITESPACE
                        RESULT_VARIABLE result ERROR_QUIET)
        if(result EQUAL 0 AND branch)
            # git says "heads/dev" when a tag has the branch's name too (the
            # dev channel's rolling `dev` tag).
            string(REGEX REPLACE "^heads/" "" branch "${branch}")
            if(branch STREQUAL "HEAD")
                # Detached: CI checks out tags (and PRs) this way. A commit
                # that is exactly a v* tag is a release build: no suffix, like
                # main. Otherwise the short commit.
                execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${source_dir}" describe --tags --exact-match --match "v*" HEAD
                                OUTPUT_VARIABLE tag RESULT_VARIABLE tag_result
                                OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
                if(tag_result EQUAL 0 AND tag)
                    set(branch "main")
                else()
                    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${source_dir}" rev-parse --short HEAD
                                    OUTPUT_VARIABLE branch OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
                endif()
            endif()
            if(NOT branch STREQUAL "main" AND NOT branch STREQUAL "master")
                set(version "${base}-${branch}")
            endif()
            execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${source_dir}" rev-parse --path-format=absolute --git-path HEAD
                            OUTPUT_VARIABLE head_file OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
            if(head_file AND EXISTS "${head_file}")
                set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${head_file}")
            endif()
        endif()
    endif()
    set(${out_var} "${version}" PARENT_SCOPE)
endfunction()

# Writes <directory>/<name>_version.h with `#define <MACRO> "<version>"`
# (rewritten only when the string changes).
function(multitap_write_version_header directory name macro version)
    file(CONFIGURE OUTPUT "${directory}/${name}_version.h"
         CONTENT "// Generated by CMake (multitap_version). Do not edit.\n#pragma once\n#define ${macro} \"${version}\"\n"
         @ONLY)
endfunction()

# Writes <directory>/<name>_commit.h with `#define <MACRO> "<short commit>"`:
# the commit `source_dir` is on, whatever its branch (the version only says the
# branch's name). "" without git (a source tarball, flatpak's sandbox: there the
# version has it). A header of its own, so a new commit compiles only what
# shows it. CMake configures again on every commit, pull and checkout: git adds
# a line to logs/HEAD on each.
function(multitap_write_commit_header directory name macro source_dir)
    set(commit "")
    find_package(Git QUIET)
    if(GIT_FOUND)
        execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${source_dir}" rev-parse --short=8 HEAD
                        OUTPUT_VARIABLE commit OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${source_dir}" rev-parse --path-format=absolute --git-path logs/HEAD
                        OUTPUT_VARIABLE log_file OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
        if(log_file AND EXISTS "${log_file}")
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${log_file}")
        endif()
    endif()
    file(CONFIGURE OUTPUT "${directory}/${name}_commit.h"
         CONTENT "// Generated by CMake (multitap_write_commit_header). Do not edit.\n#pragma once\n#define ${macro} \"${commit}\"\n"
         @ONLY)
endfunction()

# Where a build of the program `name` is copied by default, so it is easy to
# find and run: the program's own folder, the one it uses for its data
# (frontends-common's app_paths.h). Linux: $XDG_DATA_HOME/<name> (default
# ~/.local/share/<name>). macOS: ~/Library/Application Support/<name>.
# Windows: %USERPROFILE%/<name>. Sets `out_var` (in the caller) to "" for
# sanitizer builds (they need the ASan runtime, which a normal frontend
# can't load: they keep everything in the build folder) and when the home
# folder is unknown. Use it as the default of the program's
# MULTITAP_<NAME>_DIR cache variable (empty = don't copy).
function(multitap_default_install_dir out_var name)
    set(base "")
    if(MULTITAP_SANITIZE)
        set(base "")
    elseif(WIN32)
        set(base "$ENV{USERPROFILE}")
    elseif(APPLE)
        set(base "$ENV{HOME}/Library/Application Support")
    elseif(DEFINED ENV{XDG_DATA_HOME} AND IS_ABSOLUTE "$ENV{XDG_DATA_HOME}")
        set(base "$ENV{XDG_DATA_HOME}")
    else()
        set(base "$ENV{HOME}/.local/share")
    endif()
    if(base)
        set(${out_var} "${base}/${name}" PARENT_SCOPE)
    else()
        set(${out_var} "" PARENT_SCOPE)
    endif()
endfunction()

# A git worktree (its .git is a file, not a folder; so is a submodule
# checkout) doesn't copy to the install folder unless asked: parallel work in
# worktrees would otherwise overwrite the program the main checkout installed
# (the one being tried). Sets `out_var` (in the caller) to `install_dir`, or to
# "" when `source_dir` is such a checkout and the option
# MULTITAP_COPY_FROM_WORKTREE (defined here, OFF) is not on; the value of the
# cache variable itself is untouched. Call it after the program's
# MULTITAP_<NAME>_DIR is set, and use the result for the copy steps.
function(multitap_install_dir_for_checkout out_var install_dir source_dir name)
    option(MULTITAP_COPY_FROM_WORKTREE "Copy to the install folder from a git worktree too" OFF)
    if(install_dir AND EXISTS "${source_dir}/.git" AND NOT IS_DIRECTORY "${source_dir}/.git" AND
       NOT MULTITAP_COPY_FROM_WORKTREE)
        message(STATUS "${name}: a git worktree, not copied to ${install_dir} (MULTITAP_COPY_FROM_WORKTREE=ON to copy)")
        set(${out_var} "" PARENT_SCOPE)
    else()
        set(${out_var} "${install_dir}" PARENT_SCOPE)
    endif()
endfunction()
