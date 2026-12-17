#!/usr/bin/env python3
"""Checks that a module with Dawn's control-flow guards differs from its
control, the same module generated without them, only by the guards.

Usage: guards.py <guarded.spv> <control.spv>

A guard turns a branch condition `c` into `c != (zero != 0)`, where `zero` is
loaded from the push constant block that Dawn's immediates live in. The
script checks that every conditional branch in the guarded module tests a
guarded condition, and that the control has no push constants. Then it
removes the guards' instructions from the guarded module's functions, and
checks that the opcodes left are those of the control's functions, in the
same order. It ignores ids, and the types and decorations before the first
function.
"""

import struct
import sys

op_variable, op_load, op_access_chain = 59, 61, 65
op_function, op_branch_cond, op_switch = 54, 250, 251
op_i_not_equal, op_logical_not_equal = 171, 165
op_constant_true, op_constant_false = 41, 42
push_constant = 9


def main():
    guarded_path, control_path = sys.argv[1:]
    guarded, control = read(guarded_path), read(control_path)
    if any(is_push_constant(i) for i in control):
        sys.exit(f"{control_path}: the control has push constants")
    pushes = [i[1][2] for i in guarded if is_push_constant(i)]
    if len(pushes) != 1:
        sys.exit(f"{guarded_path}: expected one push constant block, found {len(pushes)}")

    # The ids that the guards compute, from the block to `c != (zero != 0)`.
    pointers, zeros, checks, guards = set(pushes), set(), set(), set()
    for opcode, words, _ in guarded:
        if opcode == op_access_chain and words[3] in pointers:
            pointers.add(words[2])
        elif opcode == op_load and words[3] in pointers:
            zeros.add(words[2])
        elif opcode == op_i_not_equal and set(words[3:5]) & zeros:
            checks.add(words[2])
        elif opcode == op_logical_not_equal and set(words[3:5]) & checks:
            guards.add(words[2])

    constants = {i[1][2] for i in guarded if i[0] in (op_constant_true, op_constant_false)}
    for opcode, words, _ in guarded:
        if opcode == op_branch_cond and words[1] not in guards | constants:
            sys.exit(f"{guarded_path}: a conditional branch isn't guarded")
        if opcode == op_switch:
            sys.exit(f"{guarded_path}: has a switch, which this check doesn't handle")

    added = pointers | zeros | checks | guards
    kept = [i[0] for i in functions(guarded) if len(i[1]) < 3 or i[1][2] not in added]
    if kept != [i[0] for i in functions(control)]:
        sys.exit(f"{guarded_path}: differs from {control_path} in more than the guards")


def is_push_constant(inst):
    return inst[0] == op_variable and inst[1][3] == push_constant


def functions(insts):
    """@return the instructions from the first OpFunction on"""
    start = next(n for n, i in enumerate(insts) if i[0] == op_function)
    return insts[start:]


def read(path):
    """@return (opcode, operand words, word offset) for each instruction"""
    with open(path, "rb") as f:
        data = f.read()
    words = struct.unpack(f"<{len(data) // 4}I", data)
    insts, i = [], 5
    while i < len(words):
        count, opcode = words[i] >> 16, words[i] & 0xFFFF
        insts.append((opcode, words[i : i + count], i))
        i += count
    return insts


if __name__ == "__main__":
    main()
