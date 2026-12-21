add_subdirectory(core)
add_subdirectory(utility)
add_subdirectory(sources)

add_subdirectory(ast)
add_subdirectory(rst)
add_subdirectory(bbt)
add_subdirectory(cet)
add_subdirectory(build)

target_sources(ance_compiler PRIVATE
        Program.cpp)
