// Writes the SPIR-V that Dawn's Vulkan backend generates for a WGSL compute
// shader on a Vulkan 1.1 device without the optional features that Dawn uses
// when it finds them. That is what Chrome sends to many Android phones.
//
// It differs from experiments/spirv/tint-spv/main.cc, which writes what Dawn
// sends to a desktop AMD or Intel GPU, in these Tint options. Each follows a
// toggle in Dawn's PhysicalDeviceVk.cpp, set from what the device lacks.
//   - SPIR-V 1.3 (UseSpirv14 off, as without VK_KHR_spirv_1_4, and always on
//     Android ARM devices)
//   - the GLSL450 memory model (UseVulkanMemoryModel off)
//   - no maximal reconvergence (UseSpirvReconvergenceMode off), unless
//     --reconvergence asks for it
//   - Tint's own bounds clamps on storage buffers and texture loads
//     (VulkanUseBufferRobustAccess2 and VulkanUseImageRobustAccess2 off,
//     as without VK_EXT_robustness2)
//   - no VK_KHR_zero_initialize_workgroup_memory or demote to helper
//     invocation, which these compute kernels don't use either way
//
// Usage: tint-spv [--reconvergence] <in.wgsl> <out.spv>
//   --reconvergence  adds the MaximallyReconvergesKHR execution mode, as Dawn
//                    does with UseSpirvReconvergenceMode on a device with
//                    VK_KHR_shader_maximal_reconvergence. Chrome leaves that
//                    toggle off.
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
    bool reconvergence = false;
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--reconvergence") {
            reconvergence = true;
        } else {
            files.push_back(arg);
        }
    }
    if (files.size() != 2) {
        std::cerr << "usage: tint-spv [--reconvergence] <in.wgsl> <out.spv>\n";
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
    options.resource_table = tint::core::ir::transform::GenerateResourceTableConfig(ir.Get(), false);
    // Robustness is on, with integer range analysis
    // (kWebGPUEnableRangeAnalysisForRobustness), so indices that analysis
    // proves in bounds aren't clamped.
    options.disable_robustness = false;
    options.disable_integer_range_analysis = false;
    options.spirv_version = tint::spirv::writer::SpvVersion::kSpv13;
    options.extensions.disable_runtime_sized_array_index_clamping = false;
    options.extensions.disable_image_robustness = false;
    options.extensions.use_vulkan_memory_model = false;
    options.extensions.use_demote_to_helper_invocation = false;
    options.extensions.use_zero_initialize_workgroup_memory = false;
    // kWebGPUDecomposeUniformBuffers turns on DecomposeUniformBuffers.
    options.extensions.use_uniform_buffers = false;
    options.extensions.use_maximal_reconvergence = reconvergence;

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
