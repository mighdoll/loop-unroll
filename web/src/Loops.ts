/** How a kernel's counted loops are written: as `for` loops, or as a copy of
 *  the body per iteration, with the index declared by `let` or `const`. */
export type Style = "loop" | "let" | "const";

export const styles: Style[] = ["loop", "let", "const"];

/** @return a WGSL loop over `i` from 0 to `count`, in the given style */
export function counted(style: Style, count: number, body: string): string {
  if (style === "loop") return `for (var i = 0; i < ${count}; i++) { ${body} }`;
  const copies = Array.from({ length: count }, (_, i) => `{ ${style} i = ${i}i; ${body} }`);
  return copies.join("\n");
}
