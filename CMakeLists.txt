cmake_minimum_required(VERSION 3.16)
include(ExternalProject)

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

# Helper function to assemble a .s file with DASM
function(add_dasm_target TARGET_NAME SOURCE_FILE OUTPUT_FILE)
    cmake_parse_arguments(ARG "" "FORMAT" "DEPENDS" ${ARGN})
    if(NOT ARG_FORMAT)
        set(ARG_FORMAT 1)
    endif()

    set(OUT_PATH "${CMAKE_CURRENT_BINARY_DIR}/${OUTPUT_FILE}")

    add_custom_command(
        OUTPUT "${OUT_PATH}"
        COMMAND "${DASM_BIN}" "${CMAKE_CURRENT_SOURCE_DIR}/${SOURCE_FILE}"
                "-f${ARG_FORMAT}"
                "-o${OUT_PATH}"
                "-I${CMAKE_CURRENT_SOURCE_DIR}/loader"
        DEPENDS "${DASM_BIN}" "${CMAKE_CURRENT_SOURCE_DIR}/${SOURCE_FILE}" ${ARG_DEPENDS}
        COMMENT "Assembling ${SOURCE_FILE} -> ${OUTPUT_FILE}"
        VERBATIM
    )

    add_custom_target(${TARGET_NAME} ALL DEPENDS "${OUT_PATH}")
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

set(ALWAYS_COMPILED_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/game/main.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/framework/shared.c"
)

set(GAME_SRC     
    ${ALWAYS_COMPILED_SOURCES}
    "${CMAKE_CURRENT_SOURCE_DIR}/framework/wrapper_c64.c"
)
set(GAME_INC_DIRS
    "${CMAKE_CURRENT_SOURCE_DIR}/game"
    "${CMAKE_CURRENT_SOURCE_DIR}/framework"
)
set(GAME_INC_FLAGS ${GAME_INC_DIRS})
list(TRANSFORM GAME_INC_FLAGS PREPEND -I)

set(GAME_RAW_PRG "${CMAKE_CURRENT_BINARY_DIR}/game.prg")
set(GAME_02_PRG  "${CMAKE_CURRENT_BINARY_DIR}/02.prg")

# Compile game/main.c with llvm-mos (capping C stack at $BFFF below the $C000 loader)
add_custom_command(
    OUTPUT "${GAME_RAW_PRG}"
    COMMAND "${LLVM_MOS_CLANG}"
            -DNDEBUG
            -Wl,--strip-all
            -Os
            -flto
            ${GAME_INC_FLAGS}
            -T "${CMAKE_SOURCE_DIR}/game/link.ld"
            ${GAME_SRC}
            -o "${GAME_RAW_PRG}"
    DEPENDS "${GAME_SRC}" "${CMAKE_SOURCE_DIR}/game/link.ld"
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

add_custom_target(build_game ALL DEPENDS "${GAME_02_PRG}")
add_dependencies(build_game exomizer_build)

find_program(C1541_EXE NAMES c1541 REQUIRED)
find_program(PETCAT_EXE NAMES petcat REQUIRED)

set(C64_OUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/out_c64")
file(MAKE_DIRECTORY "${C64_OUT_DIR}")

# Input PRGs built by earlier targets (update if build_loader / game targets also output into C64_OUT_DIR)
set(LOADER_PRG         "${CMAKE_CURRENT_BINARY_DIR}/loader.prg")
set(MAIN_PRG           "${CMAKE_CURRENT_BINARY_DIR}/main.prg")

# Final D64 & distribution artifacts in c64_out
set(DISK_IMAGE         "${C64_OUT_DIR}/woodsman.d64")
set(LOADER_LICENSE_DST "${C64_OUT_DIR}/LICENSE-c64loader.txt")
set(LICENSE_DST        "${C64_OUT_DIR}/LICENSE.txt")

# Intermediate build files (keep in build root or move to C64_OUT_DIR if you want everything together)
set(LOADER_01          "${CMAKE_CURRENT_BINARY_DIR}/01.prg")
set(LOADER_LICENSE_SRC "${CMAKE_CURRENT_SOURCE_DIR}/c64loader/README.md")
set(LOADER_LICENSE_BAS "${CMAKE_CURRENT_BINARY_DIR}/loadlicense.bas")
set(LOADER_LICENSE_PRG "${CMAKE_CURRENT_BINARY_DIR}/loadlicense.prg")
set(LICENSE_SRC        "${CMAKE_CURRENT_SOURCE_DIR}/README.md")
set(LICENSE_BAS        "${CMAKE_CURRENT_BINARY_DIR}/license.bas")
set(LICENSE_PRG        "${CMAKE_CURRENT_BINARY_DIR}/license.prg")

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
    # Format D64: write main (topmost), 01, and license (PRG)
    COMMAND "${C1541_EXE}"
            -format "woodsman,01" d64 "${DISK_IMAGE}"
            -write "${MAIN_PRG}" "main"
            -write "${LOADER_01}" "01"
            -write "${GAME_02_PRG}" "02"
            -write "${LOADER_LICENSE_PRG}" "loadlicense"
            -write "${LICENSE_PRG}" "license"
    DEPENDS "${LOADER_PRG}" "${MAIN_PRG}" "${GAME_02_PRG}" "${LOADER_LICENSE_SRC}" "${LICENSE_SRC}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/to_petscii.cmake"
    COMMENT "Creating ${DISK_IMAGE} with runnable BASIC license PRGs"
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
    "framework/wrapper_raylib.c"
)

target_compile_definitions(c64_project PRIVATE PLATFORM_RAYLIB)
target_include_directories(c64_project PRIVATE "game" "framework")
target_link_libraries(c64_project PRIVATE raylib)

# Just in case
if(APPLE)
    target_link_libraries(game_pc PRIVATE "-framework IOKit" "-framework Cocoa" "-framework OpenGL")
endif()

# Output the executable into its own folder: <build_dir>/out_raylib
set_target_properties(c64_project PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out_raylib"
)

# Copy the shaders folder next to the built executable after every build
add_custom_command(TARGET c64_project POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets/shaders"
        "$<TARGET_FILE_DIR:c64_project>/shaders"
    COMMENT "Copying assets/shaders directory to executable output directory"
)