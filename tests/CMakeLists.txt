add_executable(epi_tests
    test_main.c
    fixtures.c
    test_image.c
    test_edges.c
    test_trace.c
    test_path.c
    test_fourier.c
    test_share.c
    test_drawing.c
    test_controls.c
)
target_include_directories(epi_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(epi_tests SYSTEM PRIVATE ${CMAKE_SOURCE_DIR}/external/stb)
target_link_libraries(epi_tests PRIVATE epi_core unity::framework)
epi_set_warnings(epi_tests)
set_source_files_properties(fixtures.c PROPERTIES COMPILE_OPTIONS "-w")

add_test(NAME epi.unit COMMAND epi_tests)
