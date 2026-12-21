add_executable(ance_generator
        Definition.cpp
        DefinitionRegistry.cpp
        main.cpp

        tree/Conversion.cpp
        tree/Definition.cpp
        tree/Emitter.cpp
        tree/Extensions.cpp
        tree/Matching.cpp
        tree/MemberSummaries.cpp
        tree/Model.cpp
        tree/Validation.cpp

        utility/Strings.cpp)

set_target_properties(ance_generator PROPERTIES
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

target_include_directories(ance_generator PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(ance_generator PRIVATE ance::build_options pantor::inja)

target_precompile_headers(ance_generator PRIVATE
        <algorithm>
        <filesystem>
        <functional>
        <optional>
        <set>
        <span>
        <stdexcept>
        <string>
        <string_view>
        <utility>
        <variant>
        <vector>

        <inja/inja.hpp>
        <nlohmann/json.hpp>)

target_compile_definitions(ance_generator PRIVATE
        ANCE_TREE_TEMPLATE_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/tree/templates"
)

set(ANCE_GENERATED_INCLUDE_DIR "${PROJECT_BINARY_DIR}/generated_src" CACHE INTERNAL "Generated include directory")
