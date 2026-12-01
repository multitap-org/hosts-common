# Checks the CMake helpers: copy_presets.cmake and multitap_default_install_dir
# / multitap_install_dir_for_checkout.
# Run as: cmake -DSCRATCH=<folder> -DCMAKE_DIR=<hosts-common/cmake> -P cmake_helpers_test.cmake

cmake_minimum_required(VERSION 3.20)
include("${CMAKE_DIR}/multitap.cmake")

file(REMOVE_RECURSE "${SCRATCH}")
file(MAKE_DIRECTORY "${SCRATCH}/source/sub" "${SCRATCH}/dest")

# copy_presets: copies the tree, leaves the submodule's .git out, keeps what
# is already at the destination, removes nothing.
file(WRITE "${SCRATCH}/source/a.slangp" "new")
file(WRITE "${SCRATCH}/source/sub/b.slang" "b")
file(WRITE "${SCRATCH}/source/.git" "gitdir: elsewhere")
file(WRITE "${SCRATCH}/dest/user.slangp" "mine")
execute_process(COMMAND "${CMAKE_COMMAND}" -DSOURCE=${SCRATCH}/source -DDESTINATION=${SCRATCH}/dest/presets
                        -P "${MULTITAP_COPY_PRESETS_SCRIPT}" RESULT_VARIABLE result)
if(NOT ( result EQUAL 0 ))
    message(SEND_ERROR "FAIL copy_presets succeeds")
endif()
if(NOT ( EXISTS ${SCRATCH}/dest/presets/a.slangp ))
    message(SEND_ERROR "FAIL a file is copied")
endif()
if(NOT ( EXISTS ${SCRATCH}/dest/presets/sub/b.slang ))
    message(SEND_ERROR "FAIL a file in a subfolder is copied")
endif()
if(NOT ( NOT EXISTS ${SCRATCH}/dest/presets/.git ))
    message(SEND_ERROR "FAIL .git is left out")
endif()
if(NOT ( EXISTS ${SCRATCH}/dest/user.slangp ))
    message(SEND_ERROR "FAIL nothing is removed")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -DSOURCE=${SCRATCH}/source -P "${MULTITAP_COPY_PRESETS_SCRIPT}"
                OUTPUT_QUIET ERROR_QUIET RESULT_VARIABLE result)
if(NOT ( NOT result EQUAL 0 ))
    message(SEND_ERROR "FAIL copy_presets without DESTINATION fails")
endif()

# multitap_default_install_dir
set(MULTITAP_SANITIZE OFF)
set(ENV{XDG_DATA_HOME} "/data")
multitap_default_install_dir(dir prog)
if(WIN32 OR APPLE)
    if(dir STREQUAL "")
        message(SEND_ERROR "FAIL a default folder on this OS")
    endif()
else()
    if(NOT dir STREQUAL "/data/prog")
        message(SEND_ERROR "FAIL XDG_DATA_HOME/<name>")
    endif()
endif()
set(MULTITAP_SANITIZE ON)
multitap_default_install_dir(dir prog)
if(NOT ( dir STREQUAL "" ))
    message(SEND_ERROR "FAIL sanitizer builds don't copy")
endif()

# multitap_install_dir_for_checkout: a normal checkout (.git folder) keeps the
# folder, a worktree (.git file) loses it unless MULTITAP_COPY_FROM_WORKTREE.
file(MAKE_DIRECTORY "${SCRATCH}/main/.git" "${SCRATCH}/tree")
file(WRITE "${SCRATCH}/tree/.git" "gitdir: elsewhere")
multitap_install_dir_for_checkout(dir "/x/prog" "${SCRATCH}/main" prog)
if(NOT ( dir STREQUAL "/x/prog" ))
    message(SEND_ERROR "FAIL a normal checkout copies")
endif()
multitap_install_dir_for_checkout(dir "/x/prog" "${SCRATCH}/tree" prog)
if(NOT ( dir STREQUAL "" ))
    message(SEND_ERROR "FAIL a worktree doesn't copy")
endif()
multitap_install_dir_for_checkout(dir "" "${SCRATCH}/tree" prog)
if(NOT ( dir STREQUAL "" ))
    message(SEND_ERROR "FAIL no folder stays no folder")
endif()
set(MULTITAP_COPY_FROM_WORKTREE ON)
multitap_install_dir_for_checkout(dir "/x/prog" "${SCRATCH}/tree" prog)
if(NOT ( dir STREQUAL "/x/prog" ))
    message(SEND_ERROR "FAIL a worktree copies when asked")
endif()
