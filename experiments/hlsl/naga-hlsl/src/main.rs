//! Writes the HLSL that wgpu passes to DXC for a WGSL compute shader, using
//! the naga options that wgpu-hal's DX12 backend sets in `load_shader` and
//! `create_pipeline_layout` (wgpu-hal/src/dx12/device.rs), with wgpu's
//! default runtime checks (`ShaderRuntimeChecks::checked()`).
//!
//! Usage: naga-hlsl [--no-loop-bounding] <in.wgsl> <out.hlsl>
//!
//! The binding map assumes one bind group whose layout lists the shader's
//! bindings in order, as a layout of `"auto"` does.
use naga::back::hlsl;
use naga::valid::{Capabilities, ValidationFlags, Validator};

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let loop_bounding = !args.iter().any(|a| a == "--no-loop-bounding");
    let files: Vec<&String> = args.iter().filter(|a| !a.starts_with("--")).collect();
    let [input, output] = files[..] else {
        panic!("usage: naga-hlsl [--no-loop-bounding] <in.wgsl> <out.hlsl>")
    };
    let wgsl = std::fs::read_to_string(input).unwrap();
    std::fs::write(output, translate(&wgsl, loop_bounding)).unwrap();
}

fn translate(wgsl: &str, loop_bounding: bool) -> String {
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
    let options = hlsl::Options {
        // wgpu-hal uses the lower of the device's shader model and the one
        // that its DXC supports. DXC 1.10 supports 6.9. 6.6 stands in for a
        // device here.
        shader_model: hlsl::ShaderModel::V6_6,
        binding_map: binding_map(&module),
        fake_missing_bindings: false,
        zero_initialize_workgroup_memory: true,
        restrict_indexing: true,
        force_loop_bounding: loop_bounding,
        mesh_shader_primitive_indices_clamp: true,
        ray_query_initialization_tracking: true,
        // wgpu-hal also sets the sampler heap targets and task_dispatch_limits,
        // which these shaders don't use.
        ..Default::default()
    };
    let pipeline = hlsl::PipelineOptions {
        entry_point: Some((naga::ShaderStage::Compute, entry)),
    };
    let mut source = String::new();
    let mut writer = hlsl::Writer::new(&mut source, &options, &pipeline);
    writer.write(&module, &info, None).unwrap();
    source
}

/// Registers as wgpu-hal's `create_pipeline_layout` numbers them: each
/// binding takes the next register of its kind (CBV, SRV, or UAV), in layout
/// order, in space 0.
fn binding_map(module: &naga::Module) -> hlsl::BindingMap {
    let mut globals: Vec<_> = module
        .global_variables
        .iter()
        .filter_map(|(_, var)| var.binding.map(|b| (b, kind(module, var))))
        .collect();
    globals.sort_by_key(|(b, _)| (b.group, b.binding));
    let mut next = [0u32; 3];
    globals
        .into_iter()
        .map(|(binding, kind)| {
            let register = next[kind];
            next[kind] += 1;
            (binding, hlsl::BindTarget { register, ..Default::default() })
        })
        .collect()
}

/// @return 0 for a CBV, 1 for an SRV, and 2 for a UAV, following
/// `map_binding_type` in wgpu-hal/src/dx12/conv.rs
fn kind(module: &naga::Module, var: &naga::GlobalVariable) -> usize {
    use naga::{AddressSpace, ImageClass, StorageAccess, TypeInner};
    match var.space {
        AddressSpace::Uniform => 0,
        AddressSpace::Storage { access } if !access.contains(StorageAccess::STORE) => 1,
        AddressSpace::Storage { .. } => 2,
        _ => match module.types[var.ty].inner {
            TypeInner::Image { class: ImageClass::Storage { .. }, .. } => 2,
            TypeInner::Image { .. } => 1,
            ref other => panic!("unexpected binding type {other:?}"),
        },
    }
}
