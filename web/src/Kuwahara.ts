/* SPDX-FileCopyrightText: 2023 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/* A WGSL port of Blender's anisotropic Kuwahara filter,
 * compositor_kuwahara_anisotropic.glsl at commit 34c1fdf851cf, changed in 2026
 * to run as a benchmark. It keeps the original's arrays, loops, and arithmetic,
 * since those decide whether unrolling matters. The differences are that it
 * reads its parameters from a uniform buffer and writes to a storage buffer,
 * and that each thread finds its pixel from a one dimensional index. */

import { counted, type Style } from "./Loops.ts";
import { imageSize } from "./TestImage.ts";

/** filter size, eccentricity, and sharpness. These are Blender's defaults for
 *  the last two, and the size that Aras Pranckevicius's post measured. */
export const kuwaharaParams = new Float32Array([8, 1, 16]);

/** An implementation of the Anisotropic Kuwahara filter described in the paper:
 *
 *    Kyprianidis, Jan Eric, Henry Kang, and Jurgen Dollner. "Image and video
 *    abstraction by anisotropic Kuwahara filtering." 2009.
 *
 *  But with the polynomial weighting functions described in the paper:
 *
 *    Kyprianidis, Jan Eric, et al. "Anisotropic Kuwahara Filtering with
 *    Polynomial Weighting Functions." 2010.
 *
 *  And the sector weight function described in the paper:
 *
 *    Kyprianidis, Jan Eric. "Image and video abstraction by multi-scale
 *    anisotropic Kuwahara filtering." 2011.
 */
export function kuwaharaWgsl(style: Style): string {
  const initColor = `
    squared_color_of_sectors[i] = center_color_squared * center_weight;
    color_of_sectors[i] = center_color * center_weight;`;
  const accumulate = `
        let weight = sector_weights[i] * radial_gaussian_weight;
        weights_of_sectors[i % (number_of_sectors / 2)] += weight;

        let upper_index = i;
        color_of_sectors[upper_index] += upper_color * weight;
        squared_color_of_sectors[upper_index] += upper_color_squared * weight;

        let lower_index = (i + number_of_sectors / 2) % number_of_sectors;
        color_of_sectors[lower_index] += lower_color * weight;
        squared_color_of_sectors[lower_index] += lower_color_squared * weight;`;
  const combine = `
    let sector_weight_sum = weights_of_sectors[i % (number_of_sectors / 2)];
    color_of_sectors[i] /= sector_weight_sum;
    squared_color_of_sectors[i] /= sector_weight_sum;

    let color_mean = color_of_sectors[i];
    let squared_color_mean = squared_color_of_sectors[i];
    let color_variance = abs(squared_color_mean - color_mean * color_mean);
    let standard_deviation = dot(sqrt(color_variance.rgb), vec3f(1.0));
    let weight = 1.0 / pow(max(0.02, standard_deviation), params.sharpness);
    sum_of_weights += weight;
    weighted_sum += color_mean * weight;`;

  // The notice is in the shader text too, because minifying drops comments.
  return `
/* SPDX-FileCopyrightText: 2023 Blender Authors
 * SPDX-License-Identifier: GPL-2.0-or-later
 * Ported to WGSL and modified in 2026. */
struct Params { size: f32, eccentricity: f32, sharpness: f32 }

@group(0) @binding(0) var input_tx: texture_2d<f32>;
@group(0) @binding(1) var<storage, read_write> dst: array<vec4f>;
@group(0) @binding(2) var<uniform> params: Params;
@group(0) @binding(3) var structure_tensor_tx: texture_2d<f32>;

const pi = 3.14159265358979323846;
const sqrt1_2 = 0.70710678118654752440;
const number_of_sectors = 8;

fn square(v: f32) -> f32 { return v * v; }
fn square2(v: vec2f) -> vec2f { return v * v; }

fn texture_load(tx: texture_2d<f32>, texel: vec2i) -> vec4f {
  let texture_bounds = vec2i(textureDimensions(tx)) - 1;
  return textureLoad(tx, clamp(texel, vec2i(0), texture_bounds), 0);
}

/* Approximates exp(-pi * x) for x in [0..1]. */
fn radial_falloff(x: f32) -> f32 {
  return 0.99963078 +
    x * (-3.12538948 + x * (4.76244166 + x * (-4.41057815 + x * (2.39937989 + x * -0.58256130))));
}

@compute @workgroup_size(64)
fn main(@builtin(global_invocation_id) gid: vec3u) {
  let id = gid.x % ${imageSize * imageSize}u;
  let texel = vec2i(vec2u(id % ${imageSize}u, id / ${imageSize}u));

  /* The eigenvalues and first eigenvector of the structure tensor. */
  let encoded_structure_tensor = texture_load(structure_tensor_tx, texel);
  let dxdx = encoded_structure_tensor.x;
  let dxdy = encoded_structure_tensor.y;
  let dydy = encoded_structure_tensor.w;
  let eigenvalue_first_term = (dxdx + dydy) / 2.0;
  let eigenvalue_square_root_term = sqrt(square(dxdx - dydy) + 4.0 * square(dxdy)) / 2.0;
  let first_eigenvalue = eigenvalue_first_term + eigenvalue_square_root_term;
  let second_eigenvalue = eigenvalue_first_term - eigenvalue_square_root_term;
  let eigenvector = vec2f(first_eigenvalue - dxdx, -dxdy);
  let eigenvector_length = length(eigenvector);
  var unit_eigenvector = vec2f(1.0);
  if (eigenvector_length != 0.0) { unit_eigenvector = eigenvector / eigenvector_length; }

  /* Anisotropy is 0 for isotropic regions and 1 for entirely anisotropic ones. */
  let eigenvalue_sum = first_eigenvalue + second_eigenvalue;
  let eigenvalue_difference = first_eigenvalue - second_eigenvalue;
  var anisotropy = 0.0;
  if (eigenvalue_sum > 0.0) { anisotropy = eigenvalue_difference / eigenvalue_sum; }

  let radius = max(0.0, params.size);
  if (radius == 0.0) {
    dst[id] = texture_load(input_tx, texel);
    return;
  }

  /* An ellipse that is longer along the eigenvector for higher anisotropy, the
   * matrix that maps it to a unit disk, and its bounding box. */
  let ellipse_width_factor = (params.eccentricity + anisotropy) / params.eccentricity;
  let ellipse_width = ellipse_width_factor * radius;
  let ellipse_height = radius / ellipse_width_factor;
  let cosine = unit_eigenvector.x;
  let sine = unit_eigenvector.y;
  let inverse_ellipse_matrix = mat2x2f(
    cosine / ellipse_width, -sine / ellipse_height,
    sine / ellipse_width, cosine / ellipse_height);
  let ellipse_major_axis = ellipse_width * unit_eigenvector;
  let ellipse_minor_axis = ellipse_height * unit_eigenvector.yx * vec2f(-1.0, 1.0);
  let ellipse_bounds =
    vec2i(ceil(sqrt(square2(ellipse_major_axis) + square2(ellipse_minor_axis))));

  let sector_center_overlap_parameter = 2.0 / radius;
  let sector_envelope_angle = ((3.0 / 2.0) * pi) / f32(number_of_sectors);
  let cross_sector_overlap_parameter =
    (sector_center_overlap_parameter + cos(sector_envelope_angle)) /
    square(sin(sector_envelope_angle));

  /* Opposite sectors have equal total weights, so they share a sum. */
  var squared_color_of_sectors: array<vec4f, 8>;
  var color_of_sectors: array<vec4f, 8>;
  var weights_of_sectors: array<f32, 4>;

  let center_color = texture_load(input_tx, texel);
  let center_color_squared = center_color * center_color;
  let center_weight = 1.0 / f32(number_of_sectors);
  ${counted(style, 8, initColor)}
  ${counted(style, 4, "weights_of_sectors[i] = center_weight;")}

  /* The ellipse is symmetric, so visit half of it, and handle each pixel
   * together with its mirror image. */
  for (var y = 0; y <= ellipse_bounds.y; y++) {
    let lower_bound = select(-ellipse_bounds.x, 1, y == 0);
    for (var x = lower_bound; x <= ellipse_bounds.x; x++) {
      let disk_point = inverse_ellipse_matrix * vec2f(f32(x), f32(y));
      let disk_point_length_squared = dot(disk_point, disk_point);
      if (disk_point_length_squared > 1.0) { continue; }

      /* A pixel can contribute to several sectors. These are its weights in
       * each, from a polynomial evaluated at rotations of 45 degrees. */
      var sector_weights: array<f32, 8>;
      let polynomial = sector_center_overlap_parameter -
        cross_sector_overlap_parameter * square2(disk_point);
      sector_weights[0] = square(max(0.0, disk_point.y + polynomial.x));
      sector_weights[2] = square(max(0.0, -disk_point.x + polynomial.y));
      sector_weights[4] = square(max(0.0, -disk_point.y + polynomial.x));
      sector_weights[6] = square(max(0.0, disk_point.x + polynomial.y));
      let rotated_disk_point =
        sqrt1_2 * vec2f(disk_point.x - disk_point.y, disk_point.x + disk_point.y);
      let rotated_polynomial = sector_center_overlap_parameter -
        cross_sector_overlap_parameter * square2(rotated_disk_point);
      sector_weights[1] = square(max(0.0, rotated_disk_point.y + rotated_polynomial.x));
      sector_weights[3] = square(max(0.0, -rotated_disk_point.x + rotated_polynomial.y));
      sector_weights[5] = square(max(0.0, -rotated_disk_point.y + rotated_polynomial.x));
      sector_weights[7] = square(max(0.0, rotated_disk_point.x + rotated_polynomial.y));

      let sector_weights_sum = sector_weights[0] + sector_weights[1] + sector_weights[2] +
        sector_weights[3] + sector_weights[4] + sector_weights[5] +
        sector_weights[6] + sector_weights[7];
      let radial_gaussian_weight =
        radial_falloff(disk_point_length_squared) / sector_weights_sum;

      let upper_color = texture_load(input_tx, texel + vec2i(x, y));
      let lower_color = texture_load(input_tx, texel - vec2i(x, y));
      let upper_color_squared = upper_color * upper_color;
      let lower_color_squared = lower_color * lower_color;
      ${counted(style, 8, accumulate)}
    }
  }

  /* Favor the sectors whose colors vary least. */
  var sum_of_weights = 0.0;
  var weighted_sum = vec4f(0.0);
  ${counted(style, 8, combine)}

  if (sum_of_weights == 0.0) {
    weighted_sum = center_color;
  } else {
    weighted_sum /= sum_of_weights;
  }
  dst[id] = weighted_sum;
}`;
}
