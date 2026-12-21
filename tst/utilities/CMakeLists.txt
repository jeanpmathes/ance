add_library(ance_test_utilities STATIC
        SourceTest.cpp
        TemporaryDirectory.cpp)

target_include_directories(ance_test_utilities PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(ance_test_utilities
        PUBLIC Catch2::Catch2 ance::compiler ance::build_options)

target_precompile_headers(ance_test_utilities PRIVATE
        <filesystem>
        <format>
        <functional>
        <memory>
        <sstream>
        <string>
        <string_view>
        <utility>
        <vector>
        <catch2/catch_test_macros.hpp>)
