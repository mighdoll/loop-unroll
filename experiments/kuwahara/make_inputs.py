#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2022-2025 Blender Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later
"""Writes the Kuwahara kernel's inputs: a procedural 2048x1536 RGBA image and
its smoothed structure tensor, in Blender's half and full precision formats.

The tensor comes from numpy ports of the passes that Blender's GPU compositor
runs before the Kuwahara shader, at commit 34c1fdf851cf:
compositor_kuwahara_anisotropic_compute_structure_tensor.glsl, then
symmetric_separable_blur() with a Gaussian of radius 4 (the default
Uniformity), whose weights come from symmetric_separable_blur_weights.cc and
filter_kernel_value() in math_filter.cc.

Usage: python3 -I make_inputs.py
"""

from pathlib import Path

import numpy as np
from PIL import Image

here = Path(__file__).resolve().parent
width, height = 2048, 1536
uniformity = 4


def main():
    image = make_image()
    out = here / "inputs"
    out.mkdir(exist_ok=True)
    # Half precision: Blender stores each pass's result in an RGBA16F texture.
    half = image.astype(np.float16)
    save(out / "image.rgba16f.bin", half)
    save(out / "tensor.rgba16f.bin", smoothed_tensor(half, np.float16))
    save(out / "image.rgba32f.bin", image)
    save(out / "tensor.rgba32f.bin", smoothed_tensor(image, np.float32))
    (here / "out").mkdir(exist_ok=True)
    to_png(half, here / "out" / "image.png")
    print_workload(np.fromfile(out / "tensor.rgba16f.bin", np.float16).reshape(height, width, 4))


def make_image():
    """@return the test image as float32 RGBA in [0, 1], rows from y = 0.
    Shapes are drawn at twice the size and averaged down, to antialias edges."""
    s = 2
    y, x = np.mgrid[0 : height * s, 0 : width * s].astype(np.float32) / s
    u, v = x / width, y / height
    rgb = np.stack([0.15 + 0.35 * u, 0.25 + 0.25 * (1 - v), 0.45 - 0.2 * u + 0.1 * v], -1)
    rgb += 0.05 * soft_texture(x, y)[..., None]

    def paint(mask, color):
        rgb[mask] = color

    def blend(mask, t, a, b):
        rgb[mask] = (1 - t[mask, None]) * np.array(a) + t[mask, None] * np.array(b)

    # Siemens star: hard edges in every direction, finer toward the center.
    r, angle = polar(x, y, 520, 560)
    spoke = np.cos(24 * angle) > 0
    paint((r < 420) & spoke, (0.9, 0.85, 0.2))
    paint((r < 420) & ~spoke, (0.1, 0.15, 0.4))

    # Concentric rings with a smooth profile.
    r, _ = polar(x, y, 1500, 1050)
    blend(r < 430, 0.5 + 0.5 * np.cos(2 * np.pi * r / 24), (0.8, 0.3, 0.2), (0.2, 0.6, 0.7))

    # Hard-edged stripes whose direction changes smoothly across the region.
    theta = 0.8 * np.sin(x / 300) + 0.6 * np.cos(y / 200)
    sx, sy = x - 1550, y - 320  # from the region's center, so the stripes don't get too fine
    stripe = np.sin(2 * np.pi * (sx * np.cos(theta) + sy * np.sin(theta)) / 18) > 0
    region = (x > 1100) & (x < 2000) & (y > 80) & (y < 560)
    paint(region & stripe, (0.95, 0.95, 0.9))
    paint(region & ~stripe, (0.3, 0.2, 0.1))

    # Flat shapes with hard edges at assorted angles.
    for cx, cy, radius, color in [(180, 1180, 90, (0.9, 0.2, 0.2)), (420, 1380, 120, (0.2, 0.8, 0.3)),
                                  (980, 1180, 70, (0.95, 0.9, 0.8))]:
        paint(polar(x, y, cx, cy)[0] < radius, color)
    for cx, cy, w, h, a, color in [(650, 1200, 260, 90, 0.5, (0.1, 0.1, 0.1)),
                                   (820, 1400, 300, 60, -0.9, (0.7, 0.5, 0.9))]:
        c, sn = np.cos(a), np.sin(a)
        px, py = (x - cx) * c + (y - cy) * sn, -(x - cx) * sn + (y - cy) * c
        paint((abs(px) < w / 2) & (abs(py) < h / 2), color)
    tri = [(1000, 1480), (1250, 1080), (1050, 1250)]
    paint(inside_triangle(x, y, tri), (0.95, 0.6, 0.1))

    rgb = rgb.reshape(height, s, width, s, 3).mean((1, 3))
    rgb += np.random.default_rng(1).normal(0, 0.01, rgb.shape).astype(np.float32)
    rgba = np.concatenate([np.clip(rgb, 0, 1), np.ones((height, width, 1))], -1)
    return rgba.astype(np.float32)


def soft_texture(x, y):
    """@return a smooth pattern in about [-1, 1], from a few fixed waves."""
    waves = [(0.013, 0.004, 0.3), (-0.006, 0.011, 1.7), (0.009, -0.008, 4.1)]
    return sum(np.sin(fx * x + fy * y + p) for fx, fy, p in waves) / len(waves)


def polar(x, y, cx, cy):
    return np.hypot(x - cx, y - cy), np.arctan2(y - cy, x - cx)


def inside_triangle(x, y, pts):
    (x0, y0), (x1, y1), (x2, y2) = pts
    sides = [(x1 - x0) * (y - y0) - (y1 - y0) * (x - x0), (x2 - x1) * (y - y1) - (y2 - y1) * (x - x1),
             (x0 - x2) * (y - y2) - (y0 - y2) * (x - x2)]
    return np.all([s > 0 for s in sides], 0) | np.all([s < 0 for s in sides], 0)


def smoothed_tensor(image, dtype):
    """@return the structure tensor of image, smoothed, with each pass's result
    rounded to dtype as Blender's textures store it."""
    tensor = structure_tensor(image).astype(dtype)
    weights = blur_weights(uniformity).astype(dtype).astype(np.float32)
    horizontal = blur_rows(tensor.astype(np.float32), weights).astype(dtype)
    vertical = blur_rows(horizontal.astype(np.float32).swapaxes(0, 1), weights).swapaxes(0, 1)
    return vertical.astype(dtype)


def structure_tensor(image):
    """Port of compositor_kuwahara_anisotropic_compute_structure_tensor.glsl.
    @return float4(dxdx, dxdy, dxdy, dydy) per pixel."""
    padded = np.pad(image.astype(np.float32)[..., :3], ((1, 1), (1, 1), (0, 0)), mode="edge")

    def load(dx, dy):  # texture_load(input_tx, texel + int2(dx, dy)), clamped to the edge
        return padded[1 + dy : 1 + dy + height, 1 + dx : 1 + dx + width]

    corner_weight = np.float32(0.182)
    center_weight = np.float32(1.0) - np.float32(2.0) * corner_weight
    x_partial_derivative = (load(-1, 1) * -corner_weight + load(-1, 0) * -center_weight
                            + load(-1, -1) * -corner_weight + load(1, 1) * corner_weight
                            + load(1, 0) * center_weight + load(1, -1) * corner_weight)
    y_partial_derivative = (load(-1, 1) * corner_weight + load(0, 1) * center_weight
                            + load(1, 1) * corner_weight + load(-1, -1) * -corner_weight
                            + load(0, -1) * -center_weight + load(1, -1) * -corner_weight)
    dxdx = (x_partial_derivative * x_partial_derivative).sum(-1)
    dxdy = (x_partial_derivative * y_partial_derivative).sum(-1)
    dydy = (y_partial_derivative * y_partial_derivative).sum(-1)
    return np.stack([dxdx, dxdy, dxdy, dydy], -1)


def blur_weights(radius):
    """Port of SymmetricSeparableBlurWeights for FilterKernel::Gauss.
    @return the center weight and the weights to one side, normalized."""
    scale = np.float32(1.6)
    two_scale2 = np.float32(2) * scale * scale

    def gauss(x):  # filter_kernel_value(FilterKernel::Gauss, x)
        x = np.float32(abs(x)) * np.float32(3) * scale
        return np.float32(1) / np.sqrt(np.float32(np.pi) * two_scale2) * np.exp(-x * x / two_scale2)

    w = np.array([gauss(i / np.float32(radius)) for i in range(int(np.ceil(radius)) + 1)], np.float32)
    return w / (w[0] + 2 * w[1:].sum(dtype=np.float32))


def blur_rows(image, weights):
    """Port of compositor_symmetric_separable_blur.glsl, blurring along rows
    with loads clamped to the edge. Blender's second pass runs the same shader
    on the transposed result, so a caller blurs columns by swapping axes."""
    n = len(weights) - 1
    padded = np.pad(image, ((0, 0), (n, n), (0, 0)), mode="edge")
    w = image.shape[1]
    accumulated = image * weights[0]
    for i in range(1, n + 1):
        accumulated = accumulated + padded[:, n + i : n + i + w] * weights[i]
        accumulated = accumulated + padded[:, n - i : n - i + w] * weights[i]
    return accumulated


def save(path, array):
    array.astype(array.dtype.newbyteorder("<")).tofile(path)


def to_png(rgba, path):
    """Writes rgba (linear, rows from y = 0) as an sRGB PNG for viewing."""
    c = np.clip(rgba[..., :3].astype(np.float32), 0, 1)
    srgb = np.where(c <= 0.0031308, 12.92 * c, 1.055 * c ** (1 / 2.4) - 0.055)
    Image.fromarray((srgb * 255 + 0.5).astype(np.uint8)).save(path)


def print_workload(tensor):
    """Prints how many pixel loop iterations each pixel runs at size 8, from
    the shader's formula for the ellipse's bounding box. About 100 of them
    (half the ellipse's area, pi * 8 * 8 / 2) pass the disk test and run the
    sector loop, whatever the ellipse's shape."""
    dxdx, dxdy, dydy = (tensor[..., i].astype(np.float32) for i in (0, 1, 3))
    root = np.sqrt((dxdx - dydy) ** 2 + 4 * dxdy**2) / 2
    first, second = (dxdx + dydy) / 2 + root, (dxdx + dydy) / 2 - root
    anisotropy = np.where(first + second > 0, (first - second) / np.maximum(first + second, 1e-30), 0)
    vec = np.stack([first - dxdx, -dxdy], -1)
    length = np.linalg.norm(vec, axis=-1, keepdims=True)
    unit = np.where(length != 0, vec / np.where(length == 0, 1, length), 1)
    radius, eccentricity = 8.0, 1.0
    factor = (eccentricity + anisotropy) / eccentricity
    major = (factor * radius)[..., None] * unit
    minor = (radius / factor)[..., None] * unit[..., ::-1] * np.array([-1, 1])
    bounds = np.ceil(np.sqrt(major**2 + minor**2)).astype(int)
    iterations = (2 * bounds[..., 0] + 1) * (bounds[..., 1] + 1) - bounds[..., 0] - 1
    print(f"anisotropy: mean {anisotropy.mean():.2f}, median {np.median(anisotropy):.2f}")
    print(f"pixel loop iterations per pixel: mean {iterations.mean():.0f}, "
          f"min {iterations.min()}, max {iterations.max()}")


if __name__ == "__main__":
    main()
