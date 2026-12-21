#include <algorithm>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>

#include "generator/Definition.h"
#include "generator/DefinitionRegistry.h"

int main(int const argc, char* argv[])
{
    if (argc < 2)
    {
        std::cerr << "Usage: ance_generator <output-directory>\n";
        return EXIT_FAILURE;
    }

    std::filesystem::path const output_root = argv[1];

    try
    {
        std::ranges::for_each(
            DefinitionRegistry::getDefinitions(),
            [&output_root](Definition const* const definition) {
                definition->generate(output_root);
            }
        );
    }
    catch (std::exception const& exception)
    {
        std::cerr << "Error: " << exception.what() << "\n";
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
