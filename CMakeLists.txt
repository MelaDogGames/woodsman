cmake_minimum_required(VERSION 3.16)
include(ExternalProject)

# Putting intermediate stage files such as 10.prg, f8.prg, game.prg etc, into a separate directory.
set(STAGE_DIR "${CMAKE_CURRENT_BINARY_DIR}/stage")
file(MAKE_DIRECTORY "${STAGE_DIR}")

#set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)

project(c64_project LANGUAGES C)

# Point to the submodule, but place the output binary in the CMake build folder
set(DASM_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/dasm")
set(DASM_BUILD_DIR "${CMAKE_CURRENT_BINARY_DIR}/dasm_out")
set(DASM_BIN "${DASM_BUILD_DIR}/src/dasm${CMAKE_EXECUTABLE_SUFFIX}")

find_program(MAKE_EXE
    NAMES make mingw32-make
    REQUIRED
)

# Copy DASM sources to the build directory and compile there so the submodule stays clean
ExternalProject_Add(dasm_build
    SOURCE_DIR "${DASM_SRC_DIR}"
    BINARY_DIR "${DASM_BUILD_DIR}"
    CONFIGURE_COMMAND ${CMAKE_COMMAND} -E copy_directory "${DASM_SRC_DIR}" "${DASM_BUILD_DIR}"
    BUILD_COMMAND ${MAKE_EXE} -C "${DASM_BUILD_DIR}/src" CC=${CMAKE_C_COMPILER}
    INSTALL_COMMAND ""
    BUILD_BYPRODUCTS "${DASM_BIN}"
)

# Helper function to assemble a .s file with DASM and always generate a C symbol header
function(add_dasm_target TARGET_NAME SOURCE_FILE OUTPUT_FILE)
    cmake_parse_arguments(ARG "" "FORMAT" "DEPENDS" ${ARGN})
    if(NOT ARG_FORMAT)
        set(ARG_FORMAT 1)
    endif()

    set(OUT_PATH "${STAGE_DIR}/${OUTPUT_FILE}")
    set(SYM_PATH "${OUT_PATH}.sym")
    
    # Automatically name the header after OUTPUT_FILE (e.g., loader.prg -> loader.h)
    get_filename_component(BASE_NAME "${OUTPUT_FILE}" NAME_WE)
    set(HDR_PATH "${STAGE_DIR}/${BASE_NAME}.h")
    set(SCRIPT_PATH "${STAGE_DIR}/${TARGET_NAME}_gen_hdr.cmake")

    # Build-time script to convert DASM symbols into C #defines
    file(WRITE "${SCRIPT_PATH}" "
        file(READ \"\${SYM_FILE}\" SYM_TEXT)
        string(REGEX MATCHALL \"[A-Za-z_][A-Za-z0-9_]*[ \\t]+[0-9a-fA-F]+\" MATCHES \"\${SYM_TEXT}\")
        set(HDR_OUT \"#pragma once\\n#include <stdint.h>\\n\\n\")
        foreach(M IN LISTS MATCHES)
            string(REGEX REPLACE \"^([A-Za-z_][A-Za-z0-9_]*)[ \\t]+([0-9a-fA-F]+)\" \"#define \\\\1 0x\\\\2u\\n\" LINE \"\${M}\")
            string(APPEND HDR_OUT \"\${LINE}\")
        endforeach()
        file(WRITE \"\${HDR_FILE}\" \"\${HDR_OUT}\")
    ")

    add_custom_command(
        OUTPUT "${OUT_PATH}" "${SYM_PATH}" "${HDR_PATH}"
        COMMAND "${DASM_BIN}" "${CMAKE_CURRENT_SOURCE_DIR}/${SOURCE_FILE}"
                "-f${ARG_FORMAT}"
                "-o${OUT_PATH}"
                "-s${SYM_PATH}"
                "-I${CMAKE_CURRENT_SOURCE_DIR}/loader"
        COMMAND "${CMAKE_COMMAND}" "-DSYM_FILE=${SYM_PATH}" "-DHDR_FILE=${HDR_PATH}" -P "${SCRIPT_PATH}"
        DEPENDS "${DASM_BIN}" "${CMAKE_CURRENT_SOURCE_DIR}/${SOURCE_FILE}" ${ARG_DEPENDS}
        COMMENT "Assembling ${SOURCE_FILE} -> ${OUTPUT_FILE} (+ ${BASE_NAME}.h)"
        VERBATIM
    )

    add_custom_target(${TARGET_NAME} ALL DEPENDS "${OUT_PATH}" "${SYM_PATH}" "${HDR_PATH}")
    add_dependencies(${TARGET_NAME} dasm_build)
endfunction()

# Assemble loader.s and main.s
add_dasm_target(build_loader "loader/loader.s" "loader.prg" FORMAT 1)
add_dasm_target(build_main   "loader/main.s"   "main.prg"   FORMAT 1)

# Point to the submodule, but place the output binary in the CMake build folder
set(EXOMIZER_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/exomizer")
set(EXOMIZER_BUILD_DIR "${CMAKE_CURRENT_BINARY_DIR}/exomizer_out")
set(EXOMIZER_EXE "${EXOMIZER_BUILD_DIR}/src/exomizer${CMAKE_EXECUTABLE_SUFFIX}")

# Copy Exomizer sources to the build directory and compile there
ExternalProject_Add(exomizer_build
    SOURCE_DIR "${EXOMIZER_SRC_DIR}"
    BINARY_DIR "${EXOMIZER_BUILD_DIR}"
    CONFIGURE_COMMAND ${CMAKE_COMMAND} -E copy_directory "${EXOMIZER_SRC_DIR}" "${EXOMIZER_BUILD_DIR}"
    BUILD_COMMAND ${MAKE_EXE} -C "${EXOMIZER_BUILD_DIR}/src" CC=${CMAKE_C_COMPILER} "CFLAGS=-O2 -std=gnu17"
    INSTALL_COMMAND ""
    BUILD_BYPRODUCTS "${EXOMIZER_EXE}"
)

find_program(LLVM_MOS_CLANG 
    NAMES mos-c64-clang.bat mos-c64-clang.exe mos-c64-clang
    REQUIRED
)
get_filename_component(LLVM_MOS_BIN_DIR "${LLVM_MOS_CLANG}" DIRECTORY)
find_program(LLVM_NM
    NAMES llvm-nm.exe llvm-nm
    HINTS "${LLVM_MOS_BIN_DIR}"
    REQUIRED
)

add_subdirectory("game")

set(ALWAYS_COMPILED_SOURCES
    ${MY_GAME_SOURCES}
    "${CMAKE_CURRENT_SOURCE_DIR}/engine/shared.c"
)

set(GAME_SRC     
    ${ALWAYS_COMPILED_SOURCES}
    "${CMAKE_CURRENT_SOURCE_DIR}/engine/wrapper_c64.c"
)
set(GAME_INC_DIRS
    "${CMAKE_CURRENT_SOURCE_DIR}/game"
    "${CMAKE_CURRENT_SOURCE_DIR}/engine"
    "${STAGE_DIR}"
)
set(GAME_INC_FLAGS ${GAME_INC_DIRS})
list(TRANSFORM GAME_INC_FLAGS PREPEND -I)

set(GAME_RAW_PRG "${STAGE_DIR}/game.prg")
set(GAME_02_PRG  "${STAGE_DIR}/02.prg")

set(C64_OUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/out_c64")
file(MAKE_DIRECTORY "${C64_OUT_DIR}")

# Compile game/main.c with llvm-mos 
# Capping C stack at $BFFF below the $C000 loader
# It also caps the ZP optimizations to 96 bytes.
add_custom_command(
    OUTPUT "${GAME_RAW_PRG}"
    COMMAND "${LLVM_MOS_CLANG}"
            -DNDEBUG
            -Oz
            -fshort-enums
            -Werror=enum-conversion
            # Used for debugging engine overhead code size.
            #-Werror=enum-conversion
            #-Wl,--print-gc-sections
            #-fno-lto
            # Default.
            -flto
            -mlto-zp=90
            ${GAME_INC_FLAGS}
            -T "${CMAKE_SOURCE_DIR}/game/link.ld"
            ${GAME_SRC}
            -o "${GAME_RAW_PRG}"
    COMMAND "${CMAKE_COMMAND}"
            -DLLVM_NM=${LLVM_NM}
            -DELF_FILE=${GAME_RAW_PRG}.elf
            -DOUT_FILE=${C64_OUT_DIR}/vice_debug_vectors.txt
            -P "${CMAKE_SOURCE_DIR}/cmake/extract_vectors.cmake"
    DEPENDS ${GAME_SRC}
            "${CMAKE_SOURCE_DIR}/game/link.ld"
            "${STAGE_DIR}/loader.h"             # Generated at compile time by exporting assembly symbols.  Needs to wait.
            "${STAGE_DIR}/main.h"
    COMMENT "Compiling game/ with llvm-mos"
    VERBATIM
)

# Crunch game.prg with Exomizer raw for LoadExomizer3Raw -> 02.prg
# Note: (-B) brief output, (-c) disable literal sequences, (-P0) encoding bit lengths required by loadexomizer3.s, and (-M256) cap sequence to 256 bytes
add_custom_command(
    OUTPUT "${GAME_02_PRG}"
    COMMAND "${EXOMIZER_EXE}" raw -B -T4 -M256 -P-32 -c "${GAME_RAW_PRG}" -o "${GAME_02_PRG}"
    DEPENDS "${EXOMIZER_EXE}" "${GAME_RAW_PRG}"
    COMMENT "Crunching game.prg -> 02.prg with Exomizer"
    VERBATIM
)

# Collect all .chr and .sid files in assets/ (re-checks automatically if files are added/removed)
file(GLOB RAW_ASSETS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/*.chr"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/*.sid"
)

set(CRUNCHED_ASSETS "")
set(C1541_ASSET_ARGS "")
# Raylib is going to get the assets raw, no crunching required.
set(RAYLIB_COPY_ASSET_CMDS "")

foreach(ASSET_IN IN LISTS RAW_ASSETS)
    # Strip directory and .chr/.sid extension (e.g., "assets/03.sid" -> "03")
    get_filename_component(ASSET_NAME "${ASSET_IN}" NAME_WE)
    string(TOLOWER "${ASSET_NAME}" C64_FILE_NAME)

    # Output crunched file with .prg extension
    set(ASSET_OUT "${STAGE_DIR}/${C64_FILE_NAME}.prg")

    add_custom_command(
        OUTPUT "${ASSET_OUT}"
        COMMAND "${EXOMIZER_EXE}" raw -B -T4 -M256 -P-32 -c "${ASSET_IN}" -o "${ASSET_OUT}"
        DEPENDS "${EXOMIZER_EXE}" "${ASSET_IN}"
        COMMENT "Crunching ${ASSET_NAME} -> ${C64_FILE_NAME}.prg with Exomizer"
        VERBATIM
    )

    list(APPEND CRUNCHED_ASSETS "${ASSET_OUT}")

    # Add -write <host_file.prg> <d64_name.prg> to c1541 argument list
    list(APPEND C1541_ASSET_ARGS -write "${ASSET_OUT}" "${C64_FILE_NAME}")

    # Uncrunched .bin copy command for raylib build (e.g., "assets/03.sid" -> "assets/03.bin")
    # Note that raylib doesn't need preexisting save files, it can generate them at runtime into its saves/ folder.
    list(APPEND RAYLIB_COPY_ASSET_CMDS
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${ASSET_IN}"
            "$<TARGET_FILE_DIR:c64_project>/assets/${C64_FILE_NAME}.bin"
    )
endforeach()

# Ensures CMake runs all asset crunch commands during a normal build
add_custom_target(crunch_assets ALL DEPENDS ${CRUNCHED_ASSETS})

add_custom_target(build_game ALL DEPENDS "${GAME_02_PRG}")
add_dependencies(build_game exomizer_build)

find_program(C1541_EXE NAMES c1541 REQUIRED)
find_program(PETCAT_EXE NAMES petcat REQUIRED)

# Input PRGs built by earlier targets (update if build_loader / game targets also output into C64_OUT_DIR)
set(LOADER_PRG         "${STAGE_DIR}/loader.prg")
set(MAIN_PRG           "${STAGE_DIR}/main.prg")

# Final D64 & distribution artifacts in c64_out
set(DISK_IMAGE         "${C64_OUT_DIR}/woodsman.d64")
set(LOADER_LICENSE_SRC "${CMAKE_CURRENT_SOURCE_DIR}/c64loader/README.md")
set(LICENSE_SRC        "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE.md")
set(LOADER_LICENSE_DST "${C64_OUT_DIR}/LICENSE-c64loader.txt")
set(LICENSE_DST        "${C64_OUT_DIR}/LICENSE.txt")

# Intermediate build files (keep in build root or move to C64_OUT_DIR if you want everything together)
set(LOADER_LICENSE_BAS "${STAGE_DIR}/loadlicense.bas")
set(LOADER_LICENSE_PRG "${STAGE_DIR}/loadlicense.prg")
set(LICENSE_BAS        "${STAGE_DIR}/license.bas")
set(LICENSE_PRG        "${STAGE_DIR}/license.prg")
set(LOADER_01          "${STAGE_DIR}/01.prg")

# Build the -write arguments for save slots f8..ff
set(SAVE_DUMMY_BIN "${CMAKE_CURRENT_SOURCE_DIR}/assets/savedummy.bin")
set(C1541_SAVE_ARGS "")
foreach(SLOT IN ITEMS f8 f9 fa fb fc fd fe ff)
    list(APPEND C1541_SAVE_ARGS -write "${SAVE_DUMMY_BIN}" "${SLOT}")
endforeach()

add_custom_command(
    OUTPUT "${DISK_IMAGE}" "${LOADER_LICENSE_DST}" "${LICENSE_DST}"
    # Ensure directory exists even if cleaned mid-build
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${C64_OUT_DIR}"
    # Copy/rename loader.prg -> 01.prg
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${LOADER_PRG}" "${LOADER_01}"
    # Extract MIT license from c64loader/README.md into plain-text and BASIC source
    COMMAND "${CMAKE_COMMAND}"
            "-DSRC=${LOADER_LICENSE_SRC}"
            "-DTXT_DST=${LOADER_LICENSE_DST}"
            "-DBAS_DST=${LOADER_LICENSE_BAS}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/to_petscii.cmake"
    # Tokenize BASIC listing into a real C64 PRG using VICE's petcat
    COMMAND "${PETCAT_EXE}" -w2 -o "${LOADER_LICENSE_PRG}" -- "${LOADER_LICENSE_BAS}"
    # Extract MIT license from our README.md into plain-text and BASIC source
    COMMAND "${CMAKE_COMMAND}"
            "-DSRC=${LICENSE_SRC}"
            "-DTXT_DST=${LICENSE_DST}"
            "-DBAS_DST=${LICENSE_BAS}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/to_petscii.cmake"
    # Tokenize BASIC listing into a real C64 PRG using VICE's petcat
    COMMAND "${PETCAT_EXE}" -w2 -o "${LICENSE_PRG}" -- "${LICENSE_BAS}"
    # Format D64: write main (topmost), 01, license, and save slots
    COMMAND "${C1541_EXE}"
            -format "woodsman,01" d64 "${DISK_IMAGE}"
            -write "${MAIN_PRG}" "main"
            -write "${LOADER_LICENSE_PRG}" "loadlicense"
            -write "${LICENSE_PRG}" "license"
            -write "${LOADER_01}" "01"
            -write "${GAME_02_PRG}" "02"
            ${C1541_ASSET_ARGS}
            ${C1541_SAVE_ARGS}
    DEPENDS "${LOADER_PRG}" "${MAIN_PRG}" "${GAME_02_PRG}"
            "${LOADER_LICENSE_SRC}" "${LICENSE_SRC}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cmake/to_petscii.cmake"
            ${CRUNCHED_ASSETS}
    COMMENT "Creating ${DISK_IMAGE} with runnable BASIC license PRGs and save slots"
    VERBATIM
)

add_custom_target(build_d64 ALL DEPENDS "${DISK_IMAGE}" "${LOADER_LICENSE_DST}" "${LICENSE_DST}")
add_dependencies(build_d64 build_loader)

# And now, the Raylib build.

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(PLATFORM "Desktop" CACHE STRING "" FORCE)
set(CUSTOMIZE_BUILD ON CACHE BOOL "" FORCE)
set(SUPPORT_MODULE_RMODELS OFF CACHE BOOL "" FORCE)
set(SUPPORT_MODULE_RAUDIO OFF CACHE BOOL "" FORCE)
set(SUPPORT_CAMERA_SYSTEM OFF CACHE BOOL "" FORCE)
set(SUPPORT_SCREEN_CAPTURE OFF CACHE BOOL "" FORCE)
set(SUPPORT_COMPRESSION_API OFF CACHE BOOL "" FORCE)
set(SUPPORT_AUTOMATION_EVENTS OFF CACHE BOOL "" FORCE)
# NOTE: This means you need to construct the image using a raw struct DO NOT USE LOAD IMAGE FROM MEMORY
set(SUPPORT_FILEFORMAT_PNG OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_BMP OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_GIF OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_QOI OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_DDS OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_TTF OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_FNT OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_OBJ OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_MTL OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_IQM OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_GLTF OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_VOX OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_M3D OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_WAV OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_OGG OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_MP3 OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_QOA OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_XM OFF CACHE BOOL "" FORCE)
set(SUPPORT_FILEFORMAT_MOD OFF CACHE BOOL "" FORCE)
set(SUPPORT_IMAGE_EXPORT OFF CACHE BOOL "" FORCE)
set(SUPPORT_IMAGE_GENERATION OFF CACHE BOOL "" FORCE)
set(SUPPORT_MESH_GENERATION OFF CACHE BOOL "" FORCE)
set(SUPPORT_GPU_SKINNING OFF CACHE BOOL "" FORCE)

add_subdirectory(raylib)

add_executable(c64_project 
    ${ALWAYS_COMPILED_SOURCES}
    "engine/wrapper_raylib.c"
)

# No console on Windows if Release mode.
if(WIN32)
    set_target_properties(c64_project PROPERTIES
        WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>
    )

    if(MSVC)
        target_link_options(c64_project PRIVATE
            $<$<NOT:$<CONFIG:Debug>>:/ENTRY:mainCRTStartup>
        )
    elseif(MINGW)
        target_link_options(c64_project PRIVATE
            $<$<NOT:$<CONFIG:Debug>>:-mwindows>
        )
    endif()
endif()

target_compile_definitions(c64_project PRIVATE PLATFORM_RAYLIB)
target_include_directories(c64_project PRIVATE "game" "engine" "exomizer/rawdecrs")
target_link_libraries(c64_project PRIVATE raylib)

# Just in case
if(APPLE)
    set_target_properties(your_app PROPERTIES MACOSX_BUNDLE TRUE)
    target_link_libraries(game_pc PRIVATE "-framework IOKit" "-framework Cocoa" "-framework OpenGL")
endif()

# Output the executable into its own folder: <build_dir>/out_raylib
set_target_properties(c64_project PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out_raylib"
)

set(RAYLIB_LICENSE_SRC "${CMAKE_CURRENT_SOURCE_DIR}/raylib/LICENSE")

# Copy shaders and raw .bin assets next to the built raylib executable
add_custom_command(TARGET c64_project POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/shaders"
        "$<TARGET_FILE_DIR:c64_project>/shaders"
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:c64_project>/assets"
    ${RAYLIB_COPY_ASSET_CMDS}
    COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:c64_project>/licenses"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${LICENSE_SRC}"
        "$<TARGET_FILE_DIR:c64_project>/licenses/LICENSE.md"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${RAYLIB_LICENSE_SRC}"
        "$<TARGET_FILE_DIR:c64_project>/licenses/RAYLIB_LICENSE.md"
    COMMENT "Copying shaders and raw .bin assets to executable output directory"
    VERBATIM
)