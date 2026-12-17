#!/usr/bin/env python3
"""Sets the loop control of a SPIR-V module's counted loops to Unroll or
DontUnroll, and leaves every other word unchanged.

This is experiments/spirv/hint.py, changed to find exit tests that Dawn's
control-flow guards wrap: on Arm GPUs, Chrome 160 combines each branch
condition with a zero that the pipeline passes in, so the condition of
`i < 8` is `(i < 8) != (zero != 0)`, an OpLogicalNotEqual. The script takes
the comparison inside it as the exit test.

Usage: hint.py <unroll|dont-unroll> <expected count> <in.spv> <out.spv>

A counted loop here is one whose exit test compares an integer with a
constant, such as `i < 8`. The exit test is the first conditional branch in
the loop whose condition is an integer comparison. Tint puts it at the top
of the body. naga puts it after the block that checks its loop counter,
which compares a vec2<u32> with OpIEqual and OpAll and exits the loop on one
side. Tint adds the same check to loops whose bound it can't prove, such as
the loop over `size`. The other loops in these
kernels compare with a uniform or a computed bound, so they keep their
control. The script fails unless it changes exactly the expected number of
loops, so a change in either generator's output can't go unnoticed.
"""

import struct
import sys

op_label, op_branch, op_branch_cond = 248, 249, 250
op_loop_merge, op_constant = 246, 43
op_logical_not_equal = 165
comparisons = set(range(172, 180))  # OpUGreaterThan to OpSLessThanEqual
controls = {"unroll": 1, "dont-unroll": 2}


def main():
    mode, expected, src, dst = sys.argv[1:]
    with open(src, "rb") as f:
        data = f.read()
    words = list(struct.unpack(f"<{len(data) // 4}I", data))
    loops = counted_loops(words)
    if len(loops) != int(expected):
        sys.exit(f"{src}: found {len(loops)} counted loops, expected {expected}")
    for offset in loops:
        if words[offset + 3] != 0:
            sys.exit(f"{src}: a counted loop already has loop control {words[offset + 3]}")
        words[offset + 3] = controls[mode]
    with open(dst, "wb") as f:
        f.write(struct.pack(f"<{len(words)}I", *words))


def counted_loops(words):
    """@return the word offsets of the OpLoopMerge of each counted loop"""
    insts = instructions(words)
    constants = {i[1][2] for i in insts if i[0] == op_constant}
    defs = {i[1][2]: i for i in insts if len(i[1]) > 2 and i[0] in comparisons}
    guards = {i[1][2]: i[1][3:5] for i in insts if i[0] == op_logical_not_equal}
    blocks = basic_blocks(insts)
    found = []
    for label, body in blocks.items():
        merge = next((i for i in body if i[0] == op_loop_merge), None)
        if merge and is_counted(merge, label, blocks, defs, guards, constants):
            found.append(merge[2])
    return found


def is_counted(merge, header, blocks, defs, guards, constants):
    """Follows the loop from its header to the first integer comparison that
    decides a branch, and checks that one operand is a constant."""
    exit = merge[1][1]

    def is_exit(label):
        end = blocks[label][-1]
        return label == exit or (len(blocks[label]) == 1 and end[0] == op_branch and end[1][1] == exit)

    label, seen = header, set()
    while label not in seen and label != exit:
        seen.add(label)
        end = blocks[label][-1]
        if end[0] == op_branch:
            label = end[1][1]
            continue
        if end[0] != op_branch_cond:
            return False
        cond, then, other = end[1][1:4]
        compare = defs.get(cond)
        # A guarded condition: the comparison is one operand of the
        # OpLogicalNotEqual, and `zero != 0` the other.
        if not compare and cond in guards:
            compare = next((defs[a] for a in guards[cond] if a in defs), None)
        if compare:
            return any(arg in constants for arg in compare[1][3:5])
        # A loop counter check, from naga or Tint, exits on one side.
        if is_exit(then):
            label = other
        elif is_exit(other):
            label = then
        else:
            return False
    return False


def instructions(words):
    """@return (opcode, operand words, word offset) for each instruction"""
    insts, i = [], 5
    while i < len(words):
        count, opcode = words[i] >> 16, words[i] & 0xFFFF
        insts.append((opcode, words[i : i + count], i))
        i += count
    return insts


def basic_blocks(insts):
    """@return each block's instructions, by the id of its OpLabel"""
    blocks, current = {}, None
    for inst in insts:
        if inst[0] == op_label:
            current = blocks.setdefault(inst[1][1], [])
        elif current is not None:
            current.append(inst)
    return blocks


if __name__ == "__main__":
    main()
