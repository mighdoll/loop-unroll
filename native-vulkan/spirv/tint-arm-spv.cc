// Writes the SPIR-V that Chrome 160's Dawn (483bcc46f074) generates for a
// WGSL compute shader on an Android phone with an Arm GPU and Arm's driver.
// It sets the Tint options that ShaderModuleVk.cpp sets, with the toggles
// that PhysicalDeviceVk.cpp turns on for such a device:
//   - SPIR-V 1.3 (UseSpirv14 is off on Android ARM)
//   - VulkanGuardControlFlowConditions, from MayBeArmProprietary: every `if`,
//     break-if, and `switch` condition is combined with a zero that the
//     pipeline passes in as an immediate (a push constant), so `i < 8`
//     becomes `(i < 8) != (zero != 0)`. The zero is the only immediate of a
//     compute pipeline here, so it sits at offset 0 of a 4 byte block.
//   - PolyfillPackUnpack4x8Norm and VulkanDirectVariableAccessTransformHandle,
//     also from MayBeArmProprietary
//   - no VK_KHR_zero_initialize_workgroup_memory, which Dawn never uses on Arm
//
// Options that depend on optional device features are set as for a device
// without them, so that every Arm phone with Vulkan 1.1 can run the SPIR-V:
// the GLSL450 memory model, Tint's own bounds clamps on storage buffers and
// texture loads (no VK_EXT_robustness2), no float controls execution modes,
// and no maximal reconvergence or subgroup uniform control flow, which Chrome
// leaves off. None of these change the counted loops.
//
// Usage: tint-arm-spv [--no-guards] <in.wgsl> <out.spv>
//   --no-guards  leaves out the guards, and with them the immediate, so the
//                SPIR-V differs from Chrome's only there
//
// Build it against this Dawn revision's Tint libraries, as spirv/generate.sh
// does.
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

#include "src/tint/api/helpers/generate_bindings.h"
#include "src/tint/api/tint.h"
#include "src/tint/lang/core/ir/transform/resource_table_helper.h"
#include "src/tint/lang/spirv/writer/writer.h"
#include "src/tint/lang/wgsl/reader/reader.h"

int main(int argc, char** argv) {
    std::vector<std::string> files;
    bool guards = true;
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--no-guards") {
            guards = false;
        } else {
            files.push_back(arg);
        }
    }
    if (files.size() != 2) {
        std::cerr << "usage: tint-arm-spv [--no-guards] <in.wgsl> <out.spv>\n";
        return 2;
    }
    tint::Initialize();

    std::ifstream in(files[0]);
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    tint::wgsl::reader::Options parseOptions;
    parseOptions.allowed_features = tint::wgsl::AllowedFeatures::Everything();
    tint::Source::File file(files[0], text);
    tint::Program program = tint::wgsl::reader::Parse(&file, parseOptions);
    if (!program.IsValid()) {
        std::cerr << program.Diagnostics() << "\n";
        return 1;
    }
    auto ir = tint::wgsl::reader::ProgramToLoweredIR(program);
    if (ir != tint::Success) {
        std::cerr << ir.Failure() << "\n";
        return 1;
    }

    const std::string entry = "main";
    tint::spirv::writer::Options options;
    options.entry_point_name = entry;
    options.remapped_entry_point_name = "dawn_entry_point";
    options.strip_all_names = true;
    options.bindings = tint::GenerateBindings(ir.Get(), entry, false, false);
    options.resource_table =
        tint::core::ir::transform::GenerateResourceTableConfig(ir.Get(), false, false);
    // Robustness is on, with integer range analysis
    // (kWebGPUEnableRangeAnalysisForRobustness, on by default in Chromium).
    options.disable_robustness = false;
    options.disable_integer_range_analysis = false;
    options.spirv_version = tint::spirv::writer::SpvVersion::kSpv13;
    options.extensions.use_vulkan_memory_model = false;
    options.extensions.disable_storage_runtime_sized_array_index_clamping = false;
    options.extensions.disable_uniform_runtime_sized_array_index_clamping = false;
    options.extensions.disable_image_robustness = false;
    options.extensions.use_demote_to_helper_invocation = false;
    options.extensions.use_storage_input_output_16 = false;
    options.extensions.use_zero_initialize_workgroup_memory = false;
    // PolyFillPacked4x8DotProduct, without VK_KHR_shader_integer_dot_product.
    options.extensions.dot_4x8_packed = true;
    options.workarounds.polyfill_pack_unpack_4x8_norm = true;
    options.workarounds.dva_transform_handle = true;
    options.workarounds.cooperative_matrix_stride_is_matrix_elements = true;
    if (guards) {
        options.workarounds.guard_control_flow_conditions = true;
        options.non_constant_zero_offset = 0;
        options.minimum_immediate_size = 4;
    }

    auto result = tint::spirv::writer::Generate(ir.Get(), options);
    if (result != tint::Success) {
        std::cerr << result.Failure() << "\n";
        return 1;
    }
    const auto& words = result.Get().spirv;
    std::ofstream out(files[1], std::ios::binary);
    out.write(reinterpret_cast<const char*>(words.data()),
              static_cast<std::streamsize>(words.size() * sizeof(uint32_t)));
    return out ? 0 : 1;
}
