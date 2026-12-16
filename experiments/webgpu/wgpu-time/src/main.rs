//! Times WGSL kernels through wgpu, with the same inputs, dispatch, and rounds
//! as the harness: one command buffer per dispatch, variants taking turns, 5
//! warmup and 50 timed rounds. GPU time is the difference of timestamps
//! written at the start and end of the compute pass.
//!
//! Writes each kernel's output to `<out dir>/<name>.out.bin`, and the MSL that
//! wgpu-hal logs for it to `<out dir>/<name>.metal`. Writes the timings to
//! `<out dir>/timings.json`, in the shape of Timing.ts.
//!
//! Usage: lockf -k /tmp/gpu-timing.lock wgpu-time <out dir> wgsl...
use std::path::Path;
use std::sync::Mutex;

const ROUNDS: usize = 55;
const WARMUP: usize = 5;

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let (out_dir, files) = args
        .split_first()
        .expect("usage: wgpu-time <out dir> wgsl...");
    log::set_logger(&MSL_LOG).unwrap();
    log::set_max_level(log::LevelFilter::Debug);
    std::fs::create_dir_all(out_dir).unwrap();
    let gpu = Gpu::new();
    let kernels: Vec<Kernel> = files.iter().map(|f| gpu.kernel(f, out_dir)).collect();
    for k in &kernels {
        gpu.dispatch(k);
        std::fs::write(format!("{out_dir}/{}.out.bin", k.name), gpu.read(&gpu.dst)).unwrap();
    }
    let mut samples = vec![Vec::new(); kernels.len()];
    for round in 0..ROUNDS {
        for (k, s) in kernels.iter().zip(&mut samples) {
            let ms = gpu.dispatch(k);
            if round >= WARMUP {
                s.push(ms);
            }
        }
    }
    let rows: Vec<String> = kernels
        .iter()
        .zip(&samples)
        .map(|(k, s)| timing(&k.name, s))
        .collect();
    std::fs::write(
        format!("{out_dir}/timings.json"),
        format!("[\n{}\n]\n", rows.join(",\n")),
    )
    .unwrap();
}

/// Collects the MSL that wgpu-hal's Metal backend logs at debug level.
struct MslLog(Mutex<Vec<String>>);

static MSL_LOG: MslLog = MslLog(Mutex::new(Vec::new()));
const MSL_PREFIX: &str = "Naga generated shader for entry point";

impl log::Log for MslLog {
    fn enabled(&self, m: &log::Metadata) -> bool {
        m.target().starts_with("wgpu_hal::metal")
    }
    fn log(&self, r: &log::Record) {
        let text = r.args().to_string();
        if self.enabled(r.metadata()) && text.starts_with(MSL_PREFIX) {
            // The first line names the entry point, and the MSL follows.
            let msl = text.split_once('\n').map_or("", |(_, msl)| msl);
            self.0.lock().unwrap().push(msl.to_owned());
        }
    }
    fn flush(&self) {}
}

struct Gpu {
    device: wgpu::Device,
    queue: wgpu::Queue,
    src: wgpu::Buffer,
    dst: wgpu::Buffer,
    steps: wgpu::Buffer,
    queries: wgpu::QuerySet,
    resolve: wgpu::Buffer,
    readback: wgpu::Buffer,
    period_ns: f64,
}

struct Kernel {
    name: String,
    pipeline: wgpu::ComputePipeline,
    bind_group: wgpu::BindGroup,
}

impl Gpu {
    fn new() -> Gpu {
        let instance = wgpu::Instance::new(wgpu::InstanceDescriptor::new_without_display_handle());
        let options = wgpu::RequestAdapterOptions {
            power_preference: wgpu::PowerPreference::HighPerformance,
            ..Default::default()
        };
        let adapter = pollster::block_on(instance.request_adapter(&options)).unwrap();
        let desc = wgpu::DeviceDescriptor {
            required_features: wgpu::Features::TIMESTAMP_QUERY,
            ..Default::default()
        };
        let (device, queue) = pollster::block_on(adapter.request_device(&desc)).unwrap();
        use wgpu::BufferUsages as U;
        let storage = U::STORAGE | U::COPY_DST | U::COPY_SRC;
        let src_bytes: Vec<u8> = input_data().iter().flat_map(|f| f.to_le_bytes()).collect();
        let gpu_buffer = |size: u64, usage| {
            let desc = wgpu::BufferDescriptor {
                label: None,
                size,
                usage,
                mapped_at_creation: false,
            };
            device.create_buffer(&desc)
        };
        let src = gpu_buffer(src_bytes.len() as u64, storage);
        queue.write_buffer(&src, 0, &src_bytes);
        let dst = gpu_buffer(4 << 20, storage);
        let steps = gpu_buffer(4, U::UNIFORM | U::COPY_DST);
        queue.write_buffer(&steps, 0, &256u32.to_le_bytes());
        let queries = device.create_query_set(&wgpu::QuerySetDescriptor {
            label: None,
            ty: wgpu::QueryType::Timestamp,
            count: 2,
        });
        let resolve = gpu_buffer(16, U::QUERY_RESOLVE | U::COPY_SRC);
        let readback = gpu_buffer(4 << 20, U::MAP_READ | U::COPY_DST);
        let period_ns = queue.get_timestamp_period() as f64;
        Gpu {
            device,
            queue,
            src,
            dst,
            steps,
            queries,
            resolve,
            readback,
            period_ns,
        }
    }

    /// Compiles `file` with wgpu's default runtime checks, and saves the MSL
    /// that wgpu-hal logs for it.
    fn kernel(&self, file: &str, out_dir: &str) -> Kernel {
        let name = Path::new(file)
            .file_stem()
            .unwrap()
            .to_str()
            .unwrap()
            .to_owned();
        let code = std::fs::read_to_string(file).unwrap();
        let module = self
            .device
            .create_shader_module(wgpu::ShaderModuleDescriptor {
                label: Some(&name),
                source: wgpu::ShaderSource::Wgsl(code.into()),
            });
        let pipeline = self
            .device
            .create_compute_pipeline(&wgpu::ComputePipelineDescriptor {
                label: Some(&name),
                layout: None,
                module: &module,
                entry_point: Some("k"),
                compilation_options: Default::default(),
                cache: None,
            });
        let msl = MSL_LOG
            .0
            .lock()
            .unwrap()
            .pop()
            .expect("wgpu-hal logged no MSL");
        std::fs::write(format!("{out_dir}/{name}.metal"), msl).unwrap();
        let buffers = [&self.src, &self.dst, &self.steps];
        let entries: Vec<wgpu::BindGroupEntry> = (0..)
            .zip(buffers)
            .map(|(binding, b)| wgpu::BindGroupEntry {
                binding,
                resource: b.as_entire_binding(),
            })
            .collect();
        let bind_group = self.device.create_bind_group(&wgpu::BindGroupDescriptor {
            label: None,
            layout: &pipeline.get_bind_group_layout(0),
            entries: &entries,
        });
        Kernel {
            name,
            pipeline,
            bind_group,
        }
    }

    /// Runs `k` once in its own command buffer. @return its GPU time in ms
    fn dispatch(&self, k: &Kernel) -> f64 {
        let mut encoder = self.device.create_command_encoder(&Default::default());
        let timestamp_writes = wgpu::ComputePassTimestampWrites {
            query_set: &self.queries,
            beginning_of_pass_write_index: Some(0),
            end_of_pass_write_index: Some(1),
        };
        {
            let desc = wgpu::ComputePassDescriptor {
                label: None,
                timestamp_writes: Some(timestamp_writes),
            };
            let mut pass = encoder.begin_compute_pass(&desc);
            pass.set_pipeline(&k.pipeline);
            pass.set_bind_group(0, &k.bind_group, &[]);
            pass.dispatch_workgroups(262144 / 64, 1, 1);
        }
        self.queue.submit([encoder.finish()]);
        self.device
            .poll(wgpu::PollType::wait_indefinitely())
            .unwrap();
        // Resolve in a later submission. wgpu-hal resolves with a blit, and
        // Metal doesn't order the blit after the pass's end-of-encoder
        // sample, so resolving in the same command buffer can read the
        // previous dispatch's timestamps.
        let mut encoder = self.device.create_command_encoder(&Default::default());
        encoder.resolve_query_set(&self.queries, 0..2, &self.resolve, 0);
        self.queue.submit([encoder.finish()]);
        let ticks = self.read(&self.resolve);
        let at = |i: usize| u64::from_le_bytes(ticks[i * 8..i * 8 + 8].try_into().unwrap());
        (at(1) - at(0)) as f64 * self.period_ns / 1e6
    }

    /// @return the contents of `from`, copied through the readback buffer
    fn read(&self, from: &wgpu::Buffer) -> Vec<u8> {
        let size = from.size();
        let mut encoder = self.device.create_command_encoder(&Default::default());
        encoder.copy_buffer_to_buffer(from, 0, &self.readback, 0, size);
        self.queue.submit([encoder.finish()]);
        let slice = self.readback.slice(0..size);
        slice.map_async(wgpu::MapMode::Read, |r| r.unwrap());
        self.device
            .poll(wgpu::PollType::wait_indefinitely())
            .unwrap();
        let data = slice.get_mapped_range().unwrap().to_vec();
        self.readback.unmap();
        data
    }
}

/// @return the harness's `in` buffer: 2^18 floats from drand48 after
/// srand48(1), so that outputs can be compared with the harness's.
fn input_data() -> Vec<f32> {
    let mut x: u64 = 1 << 16 | 0x330e; // srand48(1)
    let mask = (1u64 << 48) - 1;
    (0..1 << 18)
        .map(|_| {
            x = x.wrapping_mul(0x5deece66d).wrapping_add(0xb) & mask;
            (x as f64 / (1u64 << 48) as f64) as f32
        })
        .collect()
}

/// @return a JSON object of the median and 10th and 90th percentiles of
/// `samples`, interpolated as the harness does
fn timing(name: &str, samples: &[f64]) -> String {
    let mut s = samples.to_vec();
    s.sort_by(f64::total_cmp);
    let at = |p: f64| {
        let i = p * (s.len() - 1) as f64;
        let lo = i as usize;
        let hi = (lo + 1).min(s.len() - 1);
        s[lo] + (s[hi] - s[lo]) * (i - lo as f64)
    };
    let (median, p10, p90) = (at(0.5), at(0.1), at(0.9));
    format!(r#"{{"name":"{name}","median":{median},"p10":{p10},"p90":{p90}}}"#)
}
