add_library(voodka_toolset_world_archive STATIC
    world_archive_view.cpp)
target_include_directories(voodka_toolset_world_archive PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_SOURCE_DIR}/engine/core/assets")
if(MSVC)
    target_compile_options(voodka_toolset_world_archive PRIVATE /W4)
endif()
