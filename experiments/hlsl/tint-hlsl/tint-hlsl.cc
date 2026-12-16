// Writes the HLSL that Dawn passes to DXC for a WGSL compute shader, using
// the Tint options that Dawn's D3D12 backend sets in ShaderModule::Compile
// (src/dawn/native/d3d12/ShaderModuleD3D12.cpp) with Chrome's defaults.
//
// Usage: tint-hlsl <in.wgsl> <out.hlsl>
//
// The shader's entry point must be named main.
#include <fstream>
#include <iostream>
#include <sstream>

#include "src/tint/api/helpers/generate_bindings.h"
#include "src/tint/api/tint.h"
#include "src/tint/lang/hlsl/writer/writer.h"
#include "src/tint/lang/wgsl/ast/module.h"
#include "src/tint/lang/wgsl/sem/variable.h"
#include "src/tint/lang/wgsl/reader/reader.h"

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "usage: tint-hlsl <in.wgsl> <out.hlsl>\n";
        return 1;
    }
    tint::Initialize();
    std::stringstream text;
    text << std::ifstream(argv[1]).rdbuf();
    tint::Source::File file(argv[1], text.str());
    tint::Program program = tint::wgsl::reader::Parse(&file);
    if (!program.IsValid()) {
        std::cerr << program.Diagnostics() << "\n";
        return 1;
    }
    auto ir = tint::wgsl::reader::ProgramToLoweredIR(program);
    if (ir != tint::Success) {
        std::cerr << ir.Failure() << "\n";
        return 1;
    }

    tint::hlsl::writer::Options options;
    options.entry_point_name = "main";
    // Dawn strips names unless the disable_symbol_renaming toggle is on.
    // Names don't change the compiled code, and they make the HLSL readable.
    options.strip_all_names = false;
    options.disable_robustness = false;
    // Chrome enables kWebGPUEnableRangeAnalysisForRobustness and
    // kWebGPUUseHLSL2021 by default.
    options.disable_integer_range_analysis = false;
    options.compiler = tint::hlsl::writer::Options::Compiler::kDXC_2021;
    // Dawn numbers registers per bind group layout. Register numbers don't
    // change the compiled code, so this keeps each binding's number.
    options.bindings = tint::GenerateBindings(ir.Get(), "main", false, false);
    // Dawn exempts storage buffers without dynamic offsets from the
    // robustness transform, because D3D12 bounds checks them itself.
    for (auto* var : program.AST().GlobalVariables()) {
        auto* sem = program.Sem().Get<tint::sem::GlobalVariable>(var);
        if (sem && sem->Attributes().binding_point &&
            sem->AddressSpace() == tint::core::AddressSpace::kStorage) {
            options.ignored_by_robustness_transform.push_back(*sem->Attributes().binding_point);
        }
    }

    auto result = tint::hlsl::writer::Generate(ir.Get(), options);
    if (result != tint::Success) {
        std::cerr << result.Failure() << "\n";
        return 1;
    }
    std::ofstream(argv[2]) << result->hlsl;
    tint::Shutdown();
    return 0;
}
