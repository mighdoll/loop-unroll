//! Writes the SPIR-V that wgpu passes to Vulkan for a WGSL compute shader,
//! using the naga options that wgpu-hal's Vulkan backend builds in
//! `Adapter::open` (`naga_options` in wgpu-hal/src/vulkan/adapter.rs), for a
//! Vulkan 1.1 device without VK_EXT_robustness2, VK_EXT_image_robustness, or
//! VK_KHR_zero_initialize_workgroup_memory.
//!
//! It differs from experiments/spirv/naga-spv, which follows a Vulkan 1.3
//! device with VK_EXT_robustness2, in three options: SPIR-V 1.3, `Restrict`
//! bounds checks on buffers and image loads, and the workgroup memory
//! polyfill, which these kernels don't use. wgpu-hal always sets its
//! `SEPARATE_ENTRY_POINTS` workaround, so it writes the SPIR-V when it creates
//! the pipeline, in `compile_stage` (wgpu-hal/src/vulkan/device.rs). There it
//! substitutes overrides, selects the entry point, and adds the pipeline
//! layout's binding map. wgpu's default runtime checks keep these options.
//!
//! Usage: naga-spv <in.wgsl> <out.spv>
use naga::back::spv;
use naga::proc::{BoundsCheckPolicies, BoundsCheckPolicy};
use naga::valid::{Capabilities, ValidationFlags, Validator};

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let [input, output] = &args[..] else {
        panic!("usage: naga-spv <in.wgsl> <out.spv>")
    };
    let wgsl = std::fs::read_to_string(input).unwrap();
    let words = translate(&wgsl);
    let bytes: Vec<u8> = words.iter().flat_map(|w| w.to_le_bytes()).collect();
    std::fs::write(output, bytes).unwrap();
}

fn translate(wgsl: &str) -> Vec<u32> {
    let module =
        naga::front::wgsl::parse_str(wgsl).unwrap_or_else(|e| panic!("{}", e.emit_to_string(wgsl)));
    let info = Validator::new(ValidationFlags::all(), Capabilities::default())
        .validate(&module)
        .unwrap_or_else(|e| panic!("{}", e.emit_to_string(wgsl)));
    let entry = module.entry_points[0].name.clone();
    let stage = (naga::ShaderStage::Compute, entry.as_str());
    let (module, info) = naga::back::pipeline_constants::process_overrides(
        &module,
        &info,
        Some(stage),
        &Default::default(),
    )
    .unwrap();
    // The capabilities that every Vulkan device has, plus the two that
    // desktop downlevel flags add. Features that these kernels don't use add
    // more.
    let capabilities = [
        spv::Capability::Shader,
        spv::Capability::Matrix,
        spv::Capability::Sampled1D,
        spv::Capability::Image1D,
        spv::Capability::ImageQuery,
        spv::Capability::DerivativeControl,
        spv::Capability::StorageImageExtendedFormats,
        spv::Capability::SampledCubeArray,
        spv::Capability::SampleRateShading,
    ];
    let options = spv::Options {
        // SPIR-V 1.3 for a Vulkan 1.1 device.
        lang_version: (1, 3),
        // DEBUG is off in release builds. The other two don't affect compute.
        flags: spv::WriterFlags::LABEL_VARYINGS | spv::WriterFlags::FORCE_POINT_SIZE,
        capabilities: Some(capabilities.into_iter().collect()),
        bounds_check_policies: BoundsCheckPolicies {
            index: BoundsCheckPolicy::Restrict,
            // Restrict without robustBufferAccess2 and robustImageAccess.
            buffer: BoundsCheckPolicy::Restrict,
            image_load: BoundsCheckPolicy::Restrict,
            binding_array: BoundsCheckPolicy::Unchecked,
        },
        zero_initialize_workgroup_memory: spv::ZeroInitializeWorkgroupMemoryMode::Polyfill,
        force_loop_bounding: true,
        ray_query_initialization_tracking: true,
        trace_ray_argument_validation: true,
        use_storage_input_output_16: false,
        fake_missing_bindings: false,
        binding_map: binding_map(&module),
        debug_info: None,
        // wgpu-hal sets task_dispatch_limits, which only task shaders use.
        task_dispatch_limits: None,
        mesh_shader_primitive_indices_clamp: true,
        emit_int_div_checks: true,
    };
    let pipeline = spv::PipelineOptions {
        shader_stage: naga::ShaderStage::Compute,
        entry_point: entry,
    };
    spv::write_vec(&module, &info, &options, Some(&pipeline)).unwrap()
}

/// Descriptor bindings as wgpu-hal's `create_bind_group_layout` numbers them:
/// in layout order from 0. For these kernels, whose bindings in group 0 run
/// from 0 without gaps, each keeps its WGSL binding number.
fn binding_map(module: &naga::Module) -> spv::BindingMap {
    let bindings = module.global_variables.iter().filter_map(|(_, v)| v.binding);
    bindings
        .map(|b| {
            let target = spv::BindingInfo {
                descriptor_set: b.group,
                binding: b.binding,
                binding_array_size: None,
            };
            (b, target)
        })
        .collect()
}
