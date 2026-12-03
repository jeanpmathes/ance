#include "Program.h"

#include <filesystem>
#include <ranges>
#include <span>

#include <boost/locale.hpp>

#include "Diagnostics.h"
#include "ance/Version.h"
#include "ance/build/Compiler.h"
#include "ance/core/PrintingDiagnosticSink.h"
#include "ance/sources/SourceTree.h"

namespace ance
{
    namespace
    {
        struct Arguments
        {
            // Required arguments:

            utility::Optional<std::filesystem::path> input_file;

            // Optional arguments:

            bool print_version = false;
            bool trace_enabled = false;
            bool color_enabled = true;
        };

        utility::Optional<Arguments> parseArguments(
            std::ostream& out,
            int const     argc,
            char**        argv
        )
        {
            Arguments                    arguments;
            core::PrintingDiagnosticSink printing {out, false};
            core::Reporter               reporter {
                printing,
                              {.trace_enabled = false, .warning_as_error = false}
            };

            for (char const* const argument :
                 std::span(argv, static_cast<size_t>(argc)) | std::views::drop(1))
            {
                std::string_view const arg(argument);

                if (arg == "--version")
                {
                    arguments.print_version = true;
                }
                else if (arg == "--trace")
                {
                    arguments.trace_enabled = true;
                }
                else if (arg == "--no-color")
                {
                    arguments.color_enabled = false;
                }
                else if (arg.starts_with('-'))
                {
                    reporter.error(
                        diagnostics::UnknownCliOption,
                        core::Location::nowhere()
                    ) << "Unknown command line argument: "
                      << std::string(arg);
                    return std::nullopt;
                }
                else
                {
                    if (arguments.input_file.hasValue())
                    {
                        reporter.error(
                            diagnostics::MultipleInputFiles,
                            core::Location::nowhere()
                        ) << "Multiple input files provided";
                        return std::nullopt;
                    }

                    arguments.input_file = std::filesystem::path(arg);
                }
            }

            if (!arguments.input_file.hasValue() && !arguments.print_version)
            {
                reporter.error(diagnostics::MissingInputFile, core::Location::nowhere())
                    << "No input file provided";
                return std::nullopt;
            }

            return arguments;
        }

        int run(
            std::ostream&    program_out,
            std::ostream&    compiler_out,
            Arguments const& arguments
        )
        {
            if (arguments.print_version)
            {
                program_out << "ance compiler version " << VERSION << std::endl;
                program_out << "Copyright (c) 2026 Jean Patrick Mathes" << std::endl;
                program_out << std::endl;
            }

            if (!arguments.input_file.hasValue()) return EXIT_SUCCESS;

            std::filesystem::path file_path = arguments.input_file.value();
            if (!exists(file_path))
            {
                core::PrintingDiagnosticSink printing {compiler_out, false};
                core::Reporter               reporter {
                    printing,
                                  {.trace_enabled = false, .warning_as_error = false}
                };
                reporter.error(
                    diagnostics::InputFileDoesNotExist,
                    core::Location::nowhere()
                ) << "File does not exist";
                return EXIT_FAILURE;
            }

            std::filesystem::path const base_path = file_path.parent_path();
            std::filesystem::path const file_name = file_path.filename();

            std::filesystem::path const output_path = base_path / "bld";
            create_directories(output_path);

            std::filesystem::path const debug_path = output_path / "dbg";
            create_directories(debug_path);

            sources::SourceTree          source_tree {base_path};
            core::PrintingDiagnosticSink printing {
                source_tree,
                compiler_out,
                arguments.color_enabled
            };
            core::Reporter reporter {
                printing,
                {.trace_enabled = arguments.trace_enabled,
                 .warning_as_error =
                     false} // todo: add a way to set warning_as_error as true
            };
            core::Context context {debug_path};

            build::Compiler compiler {source_tree, reporter, context};

            int exit_code = EXIT_FAILURE;

            if (compiler.compile(file_name)) exit_code = EXIT_SUCCESS;

            reporter.report();

            return exit_code;

            // todo: get the inja generation working, then pop the stash

            // todo: use code gen to improve tracing by automatically writing the trace, also creating an exit trace (with destination value) if needed (e.g. by allowing to easily access the destination of statements)

            // todo: use code gen give each some a clone method (clone would need to handle refs, so not everything would be cloneable) that can clone them, use this to refactor Function - it currently keeps a const& to the body, but now function ctor could clone instead so the class can be streamlined
            // todo: also implement function in such a way that it can be used as a key in a dictionary, should be immutable and support hashing / ordering / whatever

            // todo: try to get rid of the dynamic cast in Segementer for the control flow analysis, e.g. using a standard pass-through visitor that has nice default implementations for all methods (calling children) - generate that one

            // todo: maybe instead of string references for references/ownership of nodes, move out node constructors into separate variables, and use those variables, same for categories
            // todo: and maybe allow tree inheritance, so basing AST on EST, maybe even make the generated code compatible

            // todo: think of a way to split the large visitors into smaller files (so one header, multiple cpp, and a private header, could split for expressions/statements/...)
            // todo: analyze code quality after this

            // todo: for the tests, instead of hardcoding locations for diagnostics, use something like {|#0:local|} and then one can use 0 to refer to that, should allow nesting

            // todo: write some related documentation for this, repeat this note for the next step

            // todo: test if I can go back to a single expression rule in the grammar, instead of the current one
            // todo: needs to pass all tests
            // todo: needs to not introduce ambiguity
            // todo: needs to have PEMDAS (needs tests for that anyways)
            // todo: ordering: postfix > prefix > binary (mul > add) > () > literals > ifExpression > lambda (split lambda into ExpressionBodiedLambda and StatementBodiedLambda)

            // todo: think about the following idea: (really think it through and design, is a bit more complicated)
            // todo: instead of dynamic, static and then runtime, we would have stages
            // todo: so either code is stage 0 (runtime), or stage N > 0 (compiletime), or stage N >= 0 (anything)
            // todo: the idea would be that all code is compiled, there is no dynamic evaluation, only static
            // todo: if resolving of a name is not possible, the containing part is pushed into the next stage, similar to how we have runpoints right now
            // todo: the runpoint system would be removed, which means instead of the runner we might become a resolver, might create one per function so it can keep state and partially created tree
            // todo: we can then bring in type checking and everything, potentially with a Typer stage
            // todo: but consider also potential drawbacks of this approach, maybe things like identifier and type type would no longer make sense?
            // todo: to make sure that everything works, some expression and such would also cause the inner code to be of higher stage, meaning by function compilation is not enough, it has to do expressions as well (or actually not, there are no expressions at that point, so instead it has to put them into groups or so - this is something to consider, how do we determine which parts need to be compiled, function resolution might not be done yet, maybe we need different keywords to indiciate, or the segmented part becomes a computation graph and basic blocks are only done in lowering)
            // todo: maybe we should actually not do segmentation at all, that was just to make runner easier and allow stopping, instead we do typing and resolving on ast, so the process could be typing (find better name) -> lowering -> evaluating, meaning typing calls to resolving if not resolved yet, resolving finds parts it needs to evaluate / can evaluate, but then typing is a per-function activity so that is also not nice
            // todo: maybe take a look at actual code examples and think what to do in those cases, like what to expect for a certain program that mixes things, also think about how generics would work later, about everything already possible, and what I want to be possible later like condition compilation with if, adding code in loops
            // todo: and also potential benefits, maybe it could be possible to specificy stage of method, at least in relative terms to its parameters

            // todo: think about the division by zero issue with its warning, bring back the two commented out tests
            // todo: fundamentally, the issue is that currently we use compiler errors for things that are actually execution failures
            // todo: therefore, any report.error() followed by an abort is actually wrong
            // todo: instead, we should have a fail() function which takes a Failure that then allows printing nice diagnostics
            // todo: it could have a method which receives the message builder of the reporter, so we get the same message quality
            // todo: but the interception mechanism would add a preamble to the message (Direct CE failure: <type of failure:)
            // todo: and the fail mechanism would also create a StackTrace that contains functions and can also contain a starting intrinsic
            // todo: and that is printed nicely below the message as well
            // todo: then think about the "internal error: Warnings and errors in core code indicate a critical language or compiler issue!" message
            // todo: one could argue it is correct, it should have reject the argument before using typing or contracts
            // todo: maybe additionally to assert, we need a require statement, and then this message is displayed for all failures except require if caller is user code (and underline shows that user code)
            // todo: this would mean we would have both fail in intrinsic, and require in the language core op implementation for size
            // todo: and at require, we add a TODO that this should be replaced with formal verification / dependent typing / whatever

            // todo: also allow using fail() from user code, add a test for that
            // todo: add a TODO to add an interception mechanism

            // todo: change how the tests currently work
            // todo: make the reporter an interface, allow to inject or so, use this to also assert annotations and stack traces of messages
            // todo: also add a unit test for the report itself which asserts formatting, correct underline and such

            // todo: proceed from operators_logical tests
            // todo: begin going through old tests, converting some (and deleting them)
            // todo: go through things in first.ance, reduce it while doing that
            // todo: add coverage based tests for all current language functionality, should be specification-like, also use to enhance comments in code
            // todo: ideally, every compiler report error is caused at least once

            // todo: think about doing som of generics earlier, e.g. without using {}, instead something like foo(x: Type)(y: x) which could be done with syntactic sugar already
            // todo: write some related documentation for this, repeat this note for the next step

            // todo: finally, think about doing compilation in very basic form first, so we can merge again and extend tests for compiled programs
            // todo: maybe move all TODOs into the standard planning todoist, as a new note, and begin adapting all later notes
            // todo: write some related documentation for this, repeat this note for the next step

            // todo: integer type, integer literals (need type expressions for them, e.g. Integer(32), UnsignedInteger(64), etc.)
            // todo: ops for all integer types
            // todo: for intrinsics for integers, use a single intrinsic for the operations, e.g. "int_add" and change how intrinsics do type checks
            // todo: pretend that the intrinsics are generic and take generic parameters, e.g. intrinsic "int_add" {N} (a, b)
            // todo: to do this, add a GenericIntrinsicSignature class which is used by IntrinsicSignature, getIntrinsicSignature would take the generic parameters
            // todo: the int types can then simply use string manipulation to put the right N there
            // todo: do not forget to write more documentation comments on this matter
            // todo: write some related documentation for this, repeat this note for the next step

            // todo: the variable class is not alwe formays a variable, but can also be a constant
            // todo: as such, it should be renamed, and all other mentions of Variable as well such as VariableDeclaration
            // todo: write some related documentation for this, repeat this note for the next step

            // todo: implicit conversions

            // todo: bitwise binary ops and shifts
            // todo: write some related documentation for this, repeat this note for the next step

            // todo: reduce duplication between temporary and variable

            // todo: go through all TODOs in the other code, check if completable now or soon or maybe already completed, potentially move them here

            // todo: check grammar for ambiguity and context sensitivity, repeat this step later

            // todo: rework SourceFile class to read into single string buffer, then use string views instead of line-by-line reading

            // todo: struct types, struct types should take a Nominal parameter which makes them nominal types, and the Nominal simply takes a location (only exact same location makes them equal)
            // todo: there should also be a way to construct struct types without directly assigning them to a variable, might not even have a name in that case (or never?)
            // todo: think of a nice syntax to create structs and classes, no T{} because that would already have other meanings, and also not T()

            // todo: members and methods
            // todo: there should be a single instruction that provides member and method access
            // todo: it first checks if there is a instance member, if not it checks if there is a static member
            // todo: it also places the current 'this' / receiver in a context (or a sort of reference to it in runtime case) so that a call can use it if a function has a this argument
            // todo: but think about this a bit more, see https://en.wikipedia.org/wiki/Uniform_function_call_syntax

            // todo: better reporting: all reports should have an ID (decide whether number or string [!] ), and if possible parameters (maybe they can be extracted from the message builder stream interface, skipping char* and potentially string)
            // todo: reporter then can suppress identical reports, if already reported, using only ID, location and params for check - hash that
            // todo: trace should never be suppressed if identical
            // todo: later, when going back to the tests, they should also assert specific IDs

            // todo: rework core functions to not have that strong side effects
            // todo: especially log and include are issues - make them methods of a compiler object which is provided as a global variable
            // todo: later, for file IO, an io object would be used or similar (note that down)
            // todo: loading external functions should not have a keyword, but also use intrinsics in some way and an object, e.g. linker.link("name", Size -> Size)
            // todo:    but also think about this a bit more
            // todo: also add a compiler setting whether intrinsics are allowed to be used in user code (compiler arg), maybe an --unsafe option

            // todo: all variants of char and string types and literals, check that char might need to be called codepoint

            // todo: when adding destructors, do not forget that break/continue can also cause them to be called - scope information has to be carried over to bbt and cet
            // todo: do not forget that temporaries are also scoped and require destructors to be called, also ensure that temporaries are not usable outside their scope e.g. with invalid expansion code
            // todo:    for temporaries, they need to be statement scoped, as such the segmenter must add a scope enter and scope exit on every statement (add a is_statement_scope = true for diagnostics)
            // todo: do not forget destructors of global variables - should have reversed order of creation
            // todo: add assertion that when variable or temporary is destroyed in C++, the isDestructed flag is set to true to catch missing destructor calls
            // todo: write some good documentation on this

            // todo: add first runtime code and do actual compilation, maybe have a Lowerer visitor that works in tandem with the runner
            // todo: build a very minimal CET that heavily relies and uses intrinsics, should be close to LLVM IR in capability and nodes
            // todo: might need its own value type (defined in CET namespace), do not use the one from BBT or LLVM
            // todo: the lowering visitor should be eager to evaluation, which means that if compile time evaluation is possible, it will be done
            //       (maybe three visitors would be used: Typer, EagerEvaluator, Lowerer)
            // todo: for this, the CET value type stores whether it is available at compile time (isConstant(), Constant class) and if yes, lowerer delegates to the runner
            // todo: some handling of runner state would be needed so runner would need to be initialized and kept up to date by lowerer when entering functions and maybe scopes and such
            // todo: in a similar fashion, when the runner encounters something that is needed to be runtime, it gives control back to the lowerer, so decide which one is the better entry point
            // todo: this model makes resolving easy - resolving of identifiers always possible at compile time so eager evaluation makes special handling unnecessary
            // todo: this is the point where the tests should be brought back in, maybe deactivate those that certainly won't work yet and maybe prioritize them, add TODOs to bring them back, also improve the documentation and explanation in each working test
            // todo: also add loads of tests for all the new things, e.g. lambdas, better cmp, different types, etc. (see readme as well)
            // todo: do runtime library calls through an intrinsic, e.g. runtime_library_call, the intrinsic would check whether lib is available, would take string (from list of constants), the intrinsic itself would be a compiletime intrinsic that returns a runtime function
            // todo: if a good amount of tests is working, plan to merge into main, put all remaining TODOs into the normal planning, adapt calendar note to be used again
            // todo: write some good documentation on these decisions and ideas

            // todo: time to go back to tests, run them and such (add a mechanism to ignore tests through a file, maybe remove that later again)
            // todo: add more texts to tests, make them a bit more specification-like
            // todo: also write some documentation for each test, and some documentation to the test system in general

            // todo: begin with static typesafety, for now for runtime only, typechecking is done during lowering
            // todo: add utilities to do unification, so inference and stuff like that might also work
            // todo: thanks to eager evaluation, this should actually work easily
            // todo: write some good documentation on these decisions and ideas

            // todo: fully support the compiletime and runtime keywords
            // todo: some statements are only allowed in functions marked as compiletime and some only in runtime
            // todo: think about do-blocks, maybe they should also be markable, or maybe only one of them makes sense for them
            // todo: do not forget to also print those markers in later states, currently they are AST only
            // todo: THINK MORE ABOUT THIS: non-marked can be called from all, runtime only from runtime, compiletime only from compiletime and runtime
            // todo: write some good documentation on these decisions and ideas

            // todo: no vector types, instead array types support all operators of their element type and perform them element-wise
            // todo: no vectors yet because that has HW and alignment implications, should not be first class language element
            // todo: this should use generics, something like: op +<T1, T2, N>(a: [T1; N], b: [T2; N]) where exists(+(T1, T2))
            // todo: also rethink operator declaration to allow reworking type context so that it always creates new values

            // todo: all the pointer and allocation stuff would only work with runtime code for now

            // todo: pointer type, pointer type expression, uiptr, ptr and diff type (renamed to Diff, Pointer, UIntPointer)
            // todo: also adapt Size type to work like Diff and UIntPointer meaning that it is correctly sized depending on platform

            // todo: casting with as

            // todo: allocation and delete expressions
            // todo: addressof and pointer operations

            // todo: add sizeof (type, expression)

            // todo: add the # operator to the grammar, # takes an identifier and returns an identifier value

            // todo: check what happens when an expression that does not make sense as a statement is used as a statement, e.g. unary op, think about what to do

            // todo: correctly call copy and move functions for all linearized temporary using nodes in BBT and CET
            // todo: global variables with runtime initializers need an ordering determined using topological sort
            // todo: think about making the typeof node an intrinsic, would either require an any type or something else for the argument like overloading

            // todo: maybe parametrized function types could be a thing now, could also need generics or at least varargs
            // todo: also check if -> could replace : for function return declaration, check why not already done, maybe there is something in plans
            // todo: -> could then be used for the types

            // todo: when adding serialization of trees for cmp libraries, also serialize the trees of the core language functions and of the types
            // todo: this means on first run the compiler has to build the core language functions and types, serialize them, and later it just loads them (add a command line flag to force rebuild)
            // todo: the code gen can help, supporting automatic serialization and deserialization of trees

            // todo: the compiler should also serialize each file it compiles on EST or BBT level, so that recompilation can be avoided if the file did not change
            // todo: determine which tree is the best for this, so that no other factors like compiler parameters need to be considered
            // todo: at least BBT and CET level should support serialization

            // todo: the compile time code needs a print function that actually prints to std::cout

            // todo: think more about static type checking
            // todo: one idea - use the lowered CET for compile time evaluation as well, there would then actually be two modes of compiletime evaluation
            // todo: 1. static compiletime evaluation (SCE) - or maybe call it direct CE: runs on CET, all types and such are already evaluated and static typing is easy, very machine like
            // todo: 2. dynamic compiletime evaluation (DCE) - or maybe call it lowered/checked CE: essentially the current model, uses dynamic typing, not statically type safe
            // todo: the big question is then when to use what mode
            // todo: one idea: unmarked functions use SCE, compiletime functions use SCE except when annotated with dynamic
            // todo: alternative would be for now to always require the model used for compiletime (so either static compiletime or dynamic compiletime)
            // todo: then analyze what is actually useful and common, dynamic compiletime could also be called generator
            // todo: write some good documentation on these decisions and ideas

            // todo: some functionality would be DCE only, such as conditional fields, resolve, ...

            // todo: non-marked code (so neither runtime nor compiletime) should be able to handle pointers and such thanks to SCE as well

            // todo: rethink typeof if it is still an issue, it might be something that is not allowed in DCE mode, should be disallowed with error
            // todo: current usage of typeof in expansion (if expression, match expression) should be replaced with variable inference, in DCE it simply creates an un-allocated, untyped variable so handling that is easy

            // todo: most of the old constructors in ance would become functions / static functions

            // todo: references need more thought, for example there was the idea of reference_wrapper-like references, but they would then need to be something different than the current refs
            // todo: essentially non-null pointers, type was .T, assignment would be .x <: (where just assign to x would assign other ref)
            // todo: the current ref type maybe should not have a literal to write the type, or maybe it would be useful (e.g. r-ref in C++)
            // todo: but also, how would one call these different ref types

            // todo: with references, add very basic safety checks in the case of erase of variable which has references to it, e.g. counting them, or so
            // todo: inform about affine/linear types, think about bringing back final, something like &once T maybe

            // todo: evaluation caching - add a sort of side effect specification / analysis or at least pure/impure
            // todo: has to consider intrinsic level and what kind of scopes are passed to declare
            // todo: evaluation could then cache function results

            // todo: ensure there is a note somewhere that all old tests are converted and subsequently removed
        }
    }
}

#ifdef ANCE_RELEASE_BUILD
#define ANCE_HANDLE_ERRORS
#endif

int ance::run(
    std::ostream& program_out,
    std::ostream& compiler_out,
    int const     argc,
    char**        argv
)
{
#if defined(ANCE_HANDLE_ERRORS)
    try
    {
#endif
        boost::locale::generator const gen;
        std::locale const              loc = gen("");
        std::locale::global(loc);

        utility::Optional<Arguments> const arguments =
            parseArguments(compiler_out, argc, argv);
        if (!arguments.hasValue()) return EXIT_FAILURE;

        return run(program_out, compiler_out, arguments.value());
#if defined(ANCE_HANDLE_ERRORS)
    }
    catch (std::exception const& e)
    {
        core::PrintingDiagnosticSink printing {compiler_out, false};
        core::Reporter               reporter {
            printing,
                          {.trace_enabled = false, .warning_as_error = false}
        };

        reporter.error(
            ance::diagnostics::InternalCompilerError,
            core::Location::nowhere()
        ) << std::string(e.what());

        return EXIT_FAILURE;
    }
#endif
}
