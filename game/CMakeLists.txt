# By far the easiest way to add new scene or object C files to your project.

set(MY_GAME_SOURCES
    "${CMAKE_CURRENT_LIST_DIR}/main.c"
    "${CMAKE_CURRENT_LIST_DIR}/scene_one.c"
    "${CMAKE_CURRENT_LIST_DIR}/scene_two.c"
    PARENT_SCOPE    # KEEP, needed to devote the files to parent CMake.
)