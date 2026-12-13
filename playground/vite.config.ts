import { fileURLToPath } from "node:url";
import tailwindcss from "@tailwindcss/vite";
import react from "@vitejs/plugin-react";
import { defineConfig } from "vite";

const wdymEntry = fileURLToPath(new URL("../bindings/typescript/index.js", import.meta.url));

export default defineConfig({
  base: "./",
  plugins: [react(), tailwindcss()],
  resolve: {
    alias: { "@leumasic/wdym": wdymEntry },
  },
  server: { fs: { allow: [".."] } },
  worker: { format: "es" },
});
