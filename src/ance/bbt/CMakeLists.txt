add_subdirectory(intrinsics)

target_sources(ance_compiler PRIVATE
        ControlFlowAnalysis.cpp
        Function.cpp
        Grapher.cpp
        Printer.cpp

        Segmenter.cpp
        Segmenter.BasicBlocks.cpp
        Segmenter.Builder.cpp
        Segmenter.Declarations.cpp
        Segmenter.Expressions.cpp
        Segmenter.Statements.cpp
        Segmenter.Visitor.cpp

        Signature.cpp
        Type.cpp
        Value.cpp)
