#==============================================================================
# 15_gl_render_thread - events on the main thread, rendering on another
#==============================================================================

vne_add_example(example_15_gl_render_thread SOURCES example.cpp)

find_package(Threads REQUIRED)
target_link_libraries(example_15_gl_render_thread PRIVATE Threads::Threads)
