#include "ance/core/Context.h"

ance::core::Context::Context(std::filesystem::path const& debug_path)
    : debug_path_(debug_path)
{}
ance::core::Context::~Context() = default;
