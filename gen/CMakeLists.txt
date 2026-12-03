add_subdirectory(generator)

function(add_tree_generator NAME)
    set(DEF_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/${NAME}.cpp")
    target_sources(ance_generator PRIVATE "${DEF_SOURCE}")

    set(HEADER_OUT "${ANCE_GENERATED_INCLUDE_DIR}/ance/${NAME}/Node.h")
    set(SOURCE_OUT "${ANCE_GENERATED_INCLUDE_DIR}/ance/${NAME}/Node.generated.cpp")

    target_sources(ance_compiler PRIVATE "${SOURCE_OUT}" "${HEADER_OUT}")

    set_property(GLOBAL APPEND PROPERTY ANCE_GENERATOR_OUTPUTS "${HEADER_OUT}" "${SOURCE_OUT}")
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
