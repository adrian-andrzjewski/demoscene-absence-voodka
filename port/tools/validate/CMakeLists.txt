# Toolset validation-only composition helpers. Products link their Engine and Demo owners explicitly.
add_library(voodka_runtime_test_support INTERFACE)
target_link_libraries(voodka_runtime_test_support INTERFACE
    voodka_demo_voodka
    voodka_engine_win32)
