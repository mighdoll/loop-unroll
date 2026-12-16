"""Joins GPU timings with the native code size and hash from each binary archive.
usage: report.py <times.txt> <archive dir>"""
import hashlib, struct, sys

machoMagic = b"\xcf\xfa\xed\xfe"

def slices(b):
    """Yields the bytes of each architecture slice in a fat archive."""
    for e in "><":
        if struct.unpack_from(e + "I", b, 0)[0] in (0xCAFEBABE, 0xCBFEBABE):
            for i in range(struct.unpack_from(e + "I", b, 4)[0]):
                _, _, off, size, _ = struct.unpack_from(e + "5I", b, 8 + 20 * i)
                yield b[off : off + size]

def sections(b):
    """Yields (section name, bytes) for a 64 bit Mach-O."""
    p = 32
    for _ in range(struct.unpack_from("<I", b, 16)[0]):
        cmd, size = struct.unpack_from("<II", b, p)
        if cmd == 0x19:
            for j in range(struct.unpack_from("<I", b, p + 64)[0]):
                q = p + 72 + 80 * j
                _, n, off = struct.unpack_from("<QQI", b, q + 32)
                yield b[q : q + 16].rstrip(b"\0").decode(), b[off : off + n]
        p += size

def gpuCode(path):
    """Returns the GPU instructions. They are in a Mach-O nested in __compute."""
    for s in slices(open(path, "rb").read()):
        if s[:4] != machoMagic: continue
        for name, d in sections(s):
            if name == "__compute": return dict(sections(d))["__text"]
    raise ValueError(f"no GPU code in {path}")

times, outDir = sys.argv[1:]
print(f"{'N':>4} {'variant':<22} {'bytes':>7} {'med ms':>9} {'p10':>9} {'p90':>9}  {'code':<8} result")
for line in open(times):
    _, n, v, med, lo, hi, total, _ = line.split()
    code = gpuCode(f"{outDir}/{n}_{v}.binarchive")
    print(f"{n:>4} {v:<22} {len(code):>7} {med:>9} {lo:>9} {hi:>9}  {hashlib.sha1(code).hexdigest()[:8]} {total}")
