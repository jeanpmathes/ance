#include "generator/tree/Emitter.h"

#include <stdexcept>
#include <string>

#include <inja/inja.hpp>
#include <nlohmann/json.hpp>

#include "generator/utility/Strings.h"

namespace
{
    std::string getReferenceQualifier(tree::Member const& member)
    {
        bool const is_const = member.transfer == tree::Transfer::REFERENCE;

        switch (member.multiplicity)
        {
            case tree::Definition::Multiplicity::ONE:
                return is_const ? "const&" : "&";

            case tree::Definition::Multiplicity::ZERO_OR_ONE:
                return is_const ? "const*" : "*";

            case tree::Definition::Multiplicity::ZERO_OR_MORE:
                break;
        }

        throw std::invalid_argument(
            "References to multiple elements must be stored in a list"
        );
    }

    std::string getMemberQualifier(tree::Member const& member)
    {
        switch (member.transfer)
        {
            case tree::Transfer::COPY_TRIVIAL:
            case tree::Transfer::COPY:
            case tree::Transfer::MOVE:
                return "";

            case tree::Transfer::REFERENCE:
            case tree::Transfer::MUTABLE_REFERENCE:
                return getReferenceQualifier(member);
        }

        throw std::invalid_argument("Unknown transfer");
    }

    std::string getParameterQualifier(tree::Member const& member)
    {
        switch (member.transfer)
        {
            case tree::Transfer::COPY_TRIVIAL:
            case tree::Transfer::MOVE:
                return "";

            case tree::Transfer::COPY:
                return "const&";

            case tree::Transfer::REFERENCE:
            case tree::Transfer::MUTABLE_REFERENCE:
                return getReferenceQualifier(member);
        }

        throw std::invalid_argument("Unknown transfer");
    }

    inja::Environment createEnvironment()
    {
        inja::Environment environment(ANCE_TREE_TEMPLATE_DIRECTORY "/");

        environment.set_trim_blocks(true);
        environment.set_lstrip_blocks(true);

        environment.add_callback("snake", 1, [](inja::Arguments const& arguments) {
            return utility::toSnakeCase(arguments.at(0)->get<std::string>());
        });

        environment
            .add_callback("member_qualifier", 1, [](inja::Arguments const& arguments) {
                return getMemberQualifier(arguments.at(0)->get<tree::Member>());
            });

        environment
            .add_callback("parameter_qualifier", 1, [](inja::Arguments const& arguments) {
                return getParameterQualifier(arguments.at(0)->get<tree::Member>());
            });

        environment.add_callback(
            "fail",
            1,
            [](inja::Arguments const& arguments) -> nlohmann::json {
                throw std::runtime_error(arguments.at(0)->get<std::string>());
            }
        );

        return environment;
    }

    inja::Environment& getEnvironment()
    {
        static inja::Environment environment = createEnvironment();
        return environment;
    }
}

namespace tree
{
    void emitHeader(Model const& model, std::ostream& output)
    {
        static inja::Template const header_template =
            getEnvironment().parse_template("Node.h.inja");

        getEnvironment().render_to(output, header_template, model);
    }

    void emitSource(
        Model const&       model,
        std::string const& include_path,
        std::ostream&      output
    )
    {
        static inja::Template const source_template =
            getEnvironment().parse_template("Node.generated.cpp.inja");

        nlohmann::json data  = model;
        data["include_path"] = include_path;

        getEnvironment().render_to(output, source_template, data);
    }

    void emitConverter(Conversion const& conversion, std::ostream& output)
    {
        static inja::Template const converter_template =
            getEnvironment().parse_template("Converter.h.inja");

        getEnvironment().render_to(output, converter_template, conversion);
    }
}
