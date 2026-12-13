import createModule from "./wasm/wdym.mjs"

export const { BytePairEncoding, NormalizationStep } = await createModule()
