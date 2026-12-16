#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2023 Blender Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later
"""Checks the MSL port against a float64 numpy port of the same shader, on a
few crops of the half precision run's output.

The numpy port follows compositor_kuwahara_anisotropic.glsl at commit
34c1fdf851cf, or at 4631ff0ee2fc with --parent, and runs on the same input
files. Run the harness with --output-dir first, as README.md shows.

Usage: python3 -I reference.py [--parent] [variant ...]
"""

import sys
from pathlib import Path

import numpy as np

here = Path(__file__).resolve().parent
width, height = 2048, 1536
size, eccentricity, sharpness = 8.0, 1.0, 16.0
# 128x128 crops at x, y: diagonal stripes, the star's center, and shape edges.
crops = [(1300, 150), (460, 500), (600, 1150)]


def main():
    parent = "--parent" in sys.argv
    names = [a for a in sys.argv[1:] if not a.startswith("--")] or ["rolled", "manual"]
    commit = "4631ff0" if parent else "34c1fdf"
    image = load(here / "inputs" / "image.rgba16f.bin")
    tensor = load(here / "inputs" / "tensor.rgba16f.bin")
    for x0, y0 in crops:
        expected = kuwahara(image, tensor, x0, y0, 128, 128, parent)
        for name in names:
            gpu = load(here / "out" / f"{commit}-half" / f"{name}.output.bin")[y0 : y0 + 128, x0 : x0 + 128]
            diff = np.abs(gpu - expected)
            print(f"{commit} {name} crop ({x0}, {y0}): max diff {diff.max():.3g}, "
                  f"mean {diff.mean():.3g}, over 2^-10: {np.count_nonzero(diff > 2**-10)}")


def load(path):
    return np.fromfile(path, np.float16).reshape(height, width, 4).astype(np.float64)


def kuwahara(image, tensor, x0, y0, w, h, parent):
    """@return the shader's output for the w x h pixels at x0, y0, computed for
    all of them at once. Comments name the GLSL variables."""
    ys, xs = np.mgrid[y0 : y0 + h, x0 : x0 + w]

    def load_at(dx, dy):  # texture_load(input_tx, texel + int2(dx, dy))
        return image[np.clip(ys + dy, 0, height - 1), np.clip(xs + dx, 0, width - 1)]

    t = tensor[ys, xs]
    dxdx, dxdy, dydy = t[..., 0], t[..., 1], t[..., 3]
    root = np.sqrt((dxdx - dydy) ** 2 + 4 * dxdy**2) / 2
    first, second = (dxdx + dydy) / 2 + root, (dxdx + dydy) / 2 - root
    vec = np.stack([first - dxdx, -dxdy], -1)
    length = np.linalg.norm(vec, axis=-1, keepdims=True)
    unit = np.where(length != 0, vec / np.where(length == 0, 1, length), 1.0)
    total = first + second
    anisotropy = np.where(total > 0, (first - second) / np.where(total > 0, total, 1), 0)

    factor = (eccentricity + anisotropy) / eccentricity
    ellipse_width, ellipse_height = factor * size, size / factor
    cos, sin = unit[..., 0], unit[..., 1]
    major = ellipse_width[..., None] * unit
    minor = ellipse_height[..., None] * unit[..., ::-1] * np.array([-1, 1])
    bounds = np.ceil(np.sqrt(major**2 + minor**2)).astype(int)

    sectors = 8
    center_overlap = 2 / size
    envelope = 1.5 * np.pi / sectors
    cross_overlap = (center_overlap + np.cos(envelope)) / np.sin(envelope) ** 2

    center = load_at(0, 0)
    means = np.repeat(center[None] / sectors, sectors, 0)
    squared_means = np.repeat(center[None] ** 2 / sectors, sectors, 0)
    sums = np.full((sectors if parent else sectors // 2, h, w), 1 / sectors)

    for j in range(bounds[..., 1].max() + 1):
        for i in range(-bounds[..., 0].max(), bounds[..., 0].max() + 1):
            in_box = (j <= bounds[..., 1]) & (abs(i) <= bounds[..., 0]) & ((j > 0) | (i > 0))
            # inverse_ellipse_matrix * float2(i, j), the matrix being column-major
            px = cos / ellipse_width * i + sin / ellipse_width * j
            py = -sin / ellipse_height * i + cos / ellipse_height * j
            length_squared = px * px + py * py
            active = in_box & (length_squared <= 1)
            if not active.any():
                continue
            weights = sector_weights(px, py, center_overlap, cross_overlap)
            falloff = np.exp(-np.pi * length_squared) if parent else radial_falloff(length_squared)
            with np.errstate(divide="ignore"):  # all weights are 0 far outside the disk
                radial = np.where(active, falloff / weights.sum(0), 0)
            upper, lower = load_at(i, j), load_at(-i, -j)
            for k in range(sectors):
                weight = (weights[k] * radial)[..., None]
                low = (k + sectors // 2) % sectors
                if parent:
                    sums[k] += weight[..., 0]
                    sums[low] += weight[..., 0]
                else:
                    sums[k % (sectors // 2)] += weight[..., 0]
                means[k] += upper * weight
                squared_means[k] += upper**2 * weight
                means[low] += lower * weight
                squared_means[low] += lower**2 * weight

    sum_of_weights, weighted_sum = 0, 0
    for i in range(sectors):
        weight_sum = sums[i if parent else i % (sectors // 2)][..., None]
        mean, squared_mean = means[i] / weight_sum, squared_means[i] / weight_sum
        deviation = np.sqrt(abs(squared_mean - mean * mean)[..., :3]).sum(-1)
        weight = 1 / np.maximum(0.02, deviation) ** sharpness
        sum_of_weights = sum_of_weights + weight
        weighted_sum = weighted_sum + mean * weight[..., None]
    return np.where((sum_of_weights == 0)[..., None], center, weighted_sum / sum_of_weights[..., None])


def sector_weights(px, py, center_overlap, cross_overlap):
    """@return the 8 sector weights of the disk point px, py, as sector_weights[]."""
    def pair(x, y):
        return center_overlap - cross_overlap * x * x, center_overlap - cross_overlap * y * y

    polynomial = pair(px, py)
    rx, ry = np.sqrt(0.5) * (px - py), np.sqrt(0.5) * (px + py)
    rotated = pair(rx, ry)
    w = [py + polynomial[0], ry + rotated[0], -px + polynomial[1], -rx + rotated[1],
         -py + polynomial[0], -ry + rotated[0], px + polynomial[1], rx + rotated[1]]
    return np.stack([np.maximum(0, v) ** 2 for v in w])


def radial_falloff(x):
    return 0.99963078 + x * (-3.12538948 + x * (4.76244166 + x * (-4.41057815 + x * (
        2.39937989 + x * (-0.58256130)))))


if __name__ == "__main__":
    main()
