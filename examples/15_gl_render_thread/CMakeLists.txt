#==============================================================================
# 15_gl_render_thread - events on the main thread, rendering on another
#==============================================================================

vne_add_example(example_15_gl_render_thread SOURCES example.cpp)

find_package(Threads REQUIRED)
target_link_libraries(example_15_gl_render_thread PRIVATE Threads::Threads)

if(VNE_TARGET_PLATFORM STREQUAL "Web")
    # The page canvas moves to the render thread's worker as an OffscreenCanvas. The worker is
    # started with the page, so the thread does not wait for one to load.
    target_link_options(example_15_gl_render_thread PRIVATE
        "SHELL:-sOFFSCREENCANVAS_SUPPORT=1" "SHELL:-sPTHREAD_POOL_SIZE=1")
endif()
