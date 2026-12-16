/// @return the GPU instructions in a serialized binary archive. The archive
/// is a fat binary, and the instructions are the __text section of a Mach-O
/// nested in the __compute section of one of its slices.
func nativeCode(_ archive: [UInt8]) throws -> [UInt8] {
  for s in try slices(archive) where s.starts(with: machoMagic) {
    guard let compute = try sections(s).first(where: { $0.name == "__compute" }) else { continue }
    // the last __text, as the probe's report.py takes it
    if let text = try sections(compute.data).last(where: { $0.name == "__text" }) { return text.data }
  }
  throw HarnessError("no GPU code found in the binary archive")
}

private let machoMagic: [UInt8] = [0xcf, 0xfa, 0xed, 0xfe]

/// @return each architecture slice of a fat binary. The header is big-endian
/// in standard fat binaries, but either byte order is accepted.
private func slices(_ b: [UInt8]) throws -> [[UInt8]] {
  for big in [true, false] where [0xCAFE_BABE, 0xCBFE_BABE].contains(try u32(b, 0, big)) {
    return try (0..<u32(b, 4, big)).map { i in
      let off = try u32(b, 8 + 20 * i + 8, big), n = try u32(b, 8 + 20 * i + 12, big)
      return try bytes(b, off, n)
    }
  }
  return []
}

/// @return the name and contents of each section of a 64 bit Mach-O.
private func sections(_ b: [UInt8]) throws -> [(name: String, data: [UInt8])] {
  var out: [(name: String, data: [UInt8])] = []
  var p = 32
  for _ in 0..<(try u32(b, 16)) {
    if try u32(b, p) == 0x19 { // LC_SEGMENT_64
      for j in 0..<(try u32(b, p + 64)) {
        let q = p + 72 + 80 * j
        let name = String(decoding: try bytes(b, q, 16).prefix { $0 != 0 }, as: UTF8.self)
        let n = try u32(b, q + 40) // low half of the 64 bit size
        out.append((name, try bytes(b, u32(b, q + 48), n)))
      }
    }
    p += try u32(b, p + 4)
  }
  return out
}

private func u32(_ b: [UInt8], _ at: Int, _ big: Bool = false) throws -> Int {
  let v = try bytes(b, at, 4).reversed().reduce(0) { $0 << 8 | Int($1) }
  return big ? Int(UInt32(v).byteSwapped) : v
}

private func bytes(_ b: [UInt8], _ at: Int, _ n: Int) throws -> [UInt8] {
  guard at >= 0, n >= 0, at + n <= b.count else { throw HarnessError("malformed binary archive") }
  return Array(b[at..<(at + n)])
}
