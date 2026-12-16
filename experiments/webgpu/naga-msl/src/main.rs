//! Writes the MSL that wgpu passes to Metal for a WGSL compute shader, using
//! the naga options that wgpu-hal's Metal backend sets in `load_shader` and
//! `create_pipeline_layout` (wgpu-hal/src/metal/device.rs), with wgpu's
//! default runtime checks (`ShaderRuntimeChecks::checked()`).
//!
//! Usage: naga-msl [--no-loop-bounding] <in.wgsl> <out.metal>
//!
//! The binding map assumes the probe kernel's layout: one bind group whose
//! bindings 0 and 1 are storage buffers and binding 2 is a uniform buffer.
use naga::back::msl;
use naga::proc::{BoundsCheckPolicies, BoundsCheckPolicy};
use naga::valid::{Capabilities, ValidationFlags, Validator};

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let loop_bounding = !args.iter().any(|a| a == "--no-loop-bounding");
    let files: Vec<&String> = args.iter().filter(|a| !a.starts_with("--")).collect();
    let [input, output] = files[..] else {
        panic!("usage: naga-msl [--no-loop-bounding] <in.wgsl> <out.metal>")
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
    let checked = BoundsCheckPolicy::Restrict;
    let options = msl::Options {
        // wgpu-hal uses MSL 4.0 on macOS 26 and later.
        lang_version: (4, 0),
        per_entry_point_map: msl::EntryPointResourceMap::from([(entry.clone(), resources())]),
        fake_missing_bindings: false,
        bounds_check_policies: BoundsCheckPolicies {
            index: checked,
            buffer: checked,
            image_load: checked,
            binding_array: BoundsCheckPolicy::Unchecked,
        },
        zero_initialize_workgroup_memory: true,
        force_loop_bounding: loop_bounding,
        mesh_shader_primitive_indices_clamp: true,
        emit_int_div_checks: true,
        ray_query_initialization_tracking: true,
        // wgpu-hal also sets task_dispatch_limits, which only task shaders use.
        ..Default::default()
    };
    let pipeline = msl::PipelineOptions {
        entry_point: Some((naga::ShaderStage::Compute, entry)),
        vertex_pulling_transform: true,
        ..Default::default()
    };
    msl::write_string(&module, &info, &options, &pipeline)
        .unwrap()
        .0
}

/// Buffer slots as wgpu-hal's `create_pipeline_layout` numbers them: bindings
/// in layout order, then the sizes buffer, which it adds when the layout has
/// a storage buffer.
fn resources() -> msl::EntryPointResources {
    let target = |slot: u8, mutable: bool| msl::BindTarget {
        buffer: Some(slot),
        mutable,
        ..Default::default()
    };
    let binding = |b| naga::ResourceBinding {
        group: 0,
        binding: b,
    };
    msl::EntryPointResources {
        resources: msl::BindingMap::from([
            (binding(0), target(0, false)),
            (binding(1), target(1, true)),
            (binding(2), target(2, false)),
        ]),
        immediates_buffer: None,
        sizes_buffer: Some(3),
    }
}
