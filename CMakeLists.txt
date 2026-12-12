cmake_minimum_required(VERSION 3.18)

# Set the platform to C64 BEFORE the project() call
set(LLVM_MOS_PLATFORM c64)

# Find the LLVM-MOS SDK package
# Set CMAKE_PREFIX_PATH if llvm-mos is not in your PATH:
#   cmake -DCMAKE_PREFIX_PATH=~/llvm-mos ..
find_package(llvm-mos-sdk REQUIRED)

# Project definition
project(whisper64 C)

# Add include directory
include_directories(${CMAKE_SOURCE_DIR}/include)

# Collect all source files from src directory
set(SOURCES
    src/main.c
    src/editor_state.c
    src/screen.c
    src/editor.c
    src/reu.c
    src/screen80.c
    src/file_ops.c
    src/search.c
    src/clipboard.c
    src/help.c
    src/undo.c
    src/goto.c
    src/editfmt.c
    src/page_shift.c
    src/move_down.S
    src/conv/basic_zp.S
)

# Add the executable with all source files
add_executable(whisper64.prg ${SOURCES})
set_source_files_properties(src/page_shift.c PROPERTIES
    COMPILE_OPTIONS "-fno-builtin-memmove")
set_source_files_properties(src/move_down.S PROPERTIES LANGUAGE C)

# Optimization flags for size
target_compile_options(whisper64.prg PRIVATE -Os -ffunction-sections)
# Pull + page_remove_line overflow RAM at -Os. MinSizeRel injects -Os first;
# these later -Oz flags are what clang compiles for those files.
set_source_files_properties(
    src/screen.c src/main.c src/file_ops.c src/help.c src/search.c
    src/clipboard.c src/undo.c src/goto.c src/screen80.c src/reu.c
    PROPERTIES COMPILE_OPTIONS "-Oz")

target_link_options(whisper64.prg PRIVATE -Wl,--gc-sections -Wl,-s -Wl,-Map=whisper64.map)

# -Oz, not -Os. The label rewrite overflows RAM at -Os (heap past $D000).
# MinSizeRel injects -Os first; this later -Oz is what clang compiles.
set_source_files_properties(src/conv/basic_zp.S PROPERTIES LANGUAGE C)

set_source_files_properties(src/conv/tool_title.c PROPERTIES COMPILE_OPTIONS "-fno-lto")

# w64renum's main hits the same ld.lld register-allocator crash under LTO.
set_source_files_properties(src/conv/renum_main.c PROPERTIES COMPILE_OPTIONS "-fno-lto")

function(add_w64_tool target)
    add_executable(${target} ${ARGN})
    target_compile_options(${target} PRIVATE -Oz -ffunction-sections)
    # Heap checks read build/w64conv.map. ${target}.map would be w64conv.prg.map.
    string(REPLACE ".prg" "" _w64map "${target}")
    target_link_options(${target} PRIVATE -Wl,--gc-sections -Wl,-s
        -Wl,-Map=${_w64map}.map -Wl,-lexit-return)
endfunction()

add_w64_tool(w64conv.prg
    src/conv/conv_main.c
    src/conv/tool_title.c
    src/conv/toolui.c
    src/conv/tool_reu.c
    src/conv/token.c
    src/conv/renumber.c
    src/conv/reu_dma.c
    src/conv/basic_zp.S)

add_w64_tool(w64renum.prg
    src/conv/renum_main.c
    src/conv/tool_title.c
    src/conv/toolui.c
    src/conv/tool_reu.c
    src/conv/renumber.c
    src/conv/token.c
    src/conv/reu_dma.c
    src/conv/basic_zp.S)

add_w64_tool(w64label.prg
    src/conv/label_main.c
    src/conv/tool_title.c
    src/conv/toolui.c
    src/conv/tool_reu.c
    src/conv/renumber.c
    src/conv/token.c
    src/conv/reu_dma.c
    src/conv/basic_zp.S)

# GMod2 cartridge. Bank 0 is src/cart/boot.S. mkcrt.py packs the menu and the
# four PRGs behind it, in the order the menu and the loader expect.
add_executable(w64boot.bin src/cart/boot.S)
set_source_files_properties(src/cart/boot.S PROPERTIES LANGUAGE C)
target_link_options(w64boot.bin PRIVATE -nostartfiles -nostdlib
    -T${CMAKE_SOURCE_DIR}/src/cart/boot.ld -Wl,-Map=w64boot.map)
set_target_properties(w64boot.bin PROPERTIES
    LINK_DEPENDS ${CMAKE_SOURCE_DIR}/src/cart/boot.ld)

add_executable(w64menu.prg src/cart/menu.c)
target_compile_options(w64menu.prg PRIVATE -Oz -ffunction-sections)
target_link_options(w64menu.prg PRIVATE -Wl,--gc-sections -Wl,-s -Wl,-Map=w64menu.map)

set(W64_CRT ${CMAKE_BINARY_DIR}/whisper64.crt)
add_custom_command(
    OUTPUT ${W64_CRT}
    COMMAND python3 ${CMAKE_SOURCE_DIR}/tools/mkcrt.py ${W64_CRT}
        $<TARGET_FILE:w64boot.bin> $<TARGET_FILE:w64menu.prg>
        $<TARGET_FILE:whisper64.prg> $<TARGET_FILE:w64conv.prg>
        $<TARGET_FILE:w64renum.prg> $<TARGET_FILE:w64label.prg>
    DEPENDS w64boot.bin w64menu.prg whisper64.prg w64conv.prg w64renum.prg
        w64label.prg ${CMAKE_SOURCE_DIR}/tools/mkcrt.py
    COMMENT "Packing whisper64.crt"
)
add_custom_target(whisper64_crt ALL DEPENDS ${W64_CRT})

# Create blank REU image file (512KB) if it doesn't exist
set(REU_IMAGE "${CMAKE_SOURCE_DIR}/whisper64.reu")
set(REU_SIZE_KB 512)
add_custom_command(
    OUTPUT ${REU_IMAGE}
    COMMAND dd if=/dev/zero of=${REU_IMAGE} bs=1024 count=${REU_SIZE_KB} 2>/dev/null
    COMMENT "Creating ${REU_SIZE_KB}KB REU image"
)
add_custom_target(reu_image DEPENDS ${REU_IMAGE})
add_dependencies(whisper64.prg reu_image)
