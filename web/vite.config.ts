import { defineConfig } from "vite";

// A relative base lets dist/ be served from any path, such as GitHub Pages.
export default defineConfig({
  base: "./",
  build: { rollupOptions: { input: ["index.html", "stress.html"] } },
});
