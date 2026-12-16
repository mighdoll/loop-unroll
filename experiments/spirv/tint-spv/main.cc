// Writes the SPIR-V that Dawn's Vulkan backend generates for a WGSL compute
// shader. It sets the Tint options that ShaderModuleVk.cpp sets, with the
// toggle defaults that PhysicalDeviceVk.cpp and Dawn's default platform
// (src/dawn/platform/DawnPlatform.cpp) choose for a desktop AMD or Intel GPU
// with VK_EXT_robustness2, the Vulkan memory model, and maximal reconvergence.
// The tint command line tool doesn't expose most of these options.
//
// Usage: tint-spv [--names] [--no-reconvergence] [--android-arm] <in.wgsl> <out.spv>
//   --names             keeps symbol names, which Dawn strips by default
//   --no-reconvergence  leaves out maximal reconvergence, as older Dawn
//                       versions do, such as the one in the webgpu npm package
//   --android-arm       sets what Dawn changes for Arm's driver on Android:
//                       SPIR-V 1.3 (IsAndroidARM), and the workarounds that
//                       MayBeArmProprietary turns on in PhysicalDeviceVk.cpp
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
    bool keepNames = false;
    bool reconvergence = true;
    bool androidArm = false;
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--names") {
            keepNames = true;
        } else if (arg == "--no-reconvergence") {
            reconvergence = false;
        } else if (arg == "--android-arm") {
            androidArm = true;
        } else {
            files.push_back(arg);
        }
    }
    if (files.size() != 2) {
        std::cerr << "usage: tint-spv [--names] [--no-reconvergence] [--android-arm] "
                     "<in.wgsl> <out.spv>\n";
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
    options.strip_all_names = !keepNames;
    options.bindings = tint::GenerateBindings(ir.Get(), entry, false, false);
    options.resource_table = tint::core::ir::transform::GenerateResourceTableConfig(ir.Get(), false);
    // Robustness is on, with integer range analysis
    // (kWebGPUEnableRangeAnalysisForRobustness), so indices that analysis
    // proves in bounds aren't clamped.
    options.disable_robustness = false;
    options.disable_integer_range_analysis = false;
    // kWebGPUUseSpirv14, which Dawn turns off only on Android ARM devices.
    options.spirv_version = tint::spirv::writer::SpvVersion::kSpv14;
    // VulkanUseBufferRobustAccess2 and VulkanUseImageRobustAccess2 leave
    // runtime-sized arrays and images to the driver's robustness.
    options.extensions.disable_runtime_sized_array_index_clamping = true;
    options.extensions.disable_image_robustness = true;
    options.extensions.use_vulkan_memory_model = true;
    options.extensions.use_demote_to_helper_invocation = true;
    options.extensions.use_zero_initialize_workgroup_memory = true;
    // kWebGPUDecomposeUniformBuffers turns on DecomposeUniformBuffers.
    options.extensions.use_uniform_buffers = false;
    // UseSpirvReconvergenceMode, for a device with
    // VK_KHR_shader_maximal_reconvergence, as RADV and ANV have.
    options.extensions.use_maximal_reconvergence = reconvergence;
    if (androidArm) {
        options.spirv_version = tint::spirv::writer::SpvVersion::kSpv13;
        // Dawn never uses VK_KHR_zero_initialize_workgroup_memory on Arm.
        options.extensions.use_zero_initialize_workgroup_memory = false;
        options.workarounds.polyfill_pack_unpack_4x8_norm = true;
        options.workarounds.dva_transform_handle = true;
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
