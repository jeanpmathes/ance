add_subdirectory(generator)

function(add_tree_generator SOURCE)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "TREES;CONVERTERS")

    if (ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "add_tree_generator(${SOURCE}): unexpected arguments: ${ARG_UNPARSED_ARGUMENTS}")
    endif ()

    if (NOT ARG_TREES)
        message(FATAL_ERROR "add_tree_generator(${SOURCE}): at least one tree must be given with TREES")
    endif ()

    set(DEF_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/${SOURCE}.cpp")
    target_sources(ance_generator PRIVATE "${DEF_SOURCE}")

    foreach (TREE IN LISTS ARG_TREES)
        set(HEADER_OUT "${ANCE_GENERATED_INCLUDE_DIR}/ance/${TREE}/Node.h")
        set(SOURCE_OUT "${ANCE_GENERATED_INCLUDE_DIR}/ance/${TREE}/Node.generated.cpp")

        target_sources(ance_compiler PRIVATE "${SOURCE_OUT}" "${HEADER_OUT}")

        set_property(GLOBAL APPEND PROPERTY ANCE_GENERATOR_OUTPUTS "${HEADER_OUT}" "${SOURCE_OUT}")
    endforeach ()

    foreach (CONVERTER IN LISTS ARG_CONVERTERS)
        set(CONVERTER_OUT "${ANCE_GENERATED_INCLUDE_DIR}/ance/${CONVERTER}")

        target_sources(ance_compiler PRIVATE "${CONVERTER_OUT}")

        set_property(GLOBAL APPEND PROPERTY ANCE_GENERATOR_OUTPUTS "${CONVERTER_OUT}")
    endforeach ()
endfunction()

add_subdirectory(tree)

get_property(ANCE_GENERATOR_OUTPUTS GLOBAL PROPERTY ANCE_GENERATOR_OUTPUTS)

file(GLOB_RECURSE ANCE_GENERATOR_TEMPLATES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/generator/*.inja")

get_filename_component(ANCE_COMPILER_DIRECTORY "${CMAKE_CXX_COMPILER}" DIRECTORY)
find_program(ANCE_CLANG_FORMAT clang-format PATHS "${ANCE_COMPILER_DIRECTORY}" NO_DEFAULT_PATH)
find_program(ANCE_CLANG_FORMAT clang-format)

if (ANCE_CLANG_FORMAT)
    set(ANCE_FORMAT_GENERATED_COMMAND
            COMMAND "${ANCE_CLANG_FORMAT}" -i "--style=file:${PROJECT_SOURCE_DIR}/.clang-format" ${ANCE_GENERATOR_OUTPUTS})
else ()
    message(STATUS "clang-format not found, generated code will not be formatted")
endif ()

add_custom_command(
        OUTPUT ${ANCE_GENERATOR_OUTPUTS}
        COMMAND ance_generator "${ANCE_GENERATED_INCLUDE_DIR}"
        ${ANCE_FORMAT_GENERATED_COMMAND}
        DEPENDS ance_generator ${ANCE_GENERATOR_TEMPLATES} "${PROJECT_SOURCE_DIR}/.clang-format"
        COMMENT "Running ance_generator"
        VERBATIM
)

add_custom_target(ance_generate DEPENDS ${ANCE_GENERATOR_OUTPUTS})

add_dependencies(ance_compiler ance_generate)
