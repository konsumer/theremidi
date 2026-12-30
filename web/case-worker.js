import createOpenSCAD from 'https://cdn.jsdelivr.net/npm/@lofcz/openscad-wasm@0.0.2/openscad.js'
import { defines } from './scad.js'

const WASM = 'https://cdn.jsdelivr.net/npm/@lofcz/openscad-wasm@0.0.2/openscad.wasm'
let compiled

// Each run needs a fresh copy of OpenSCAD, but it is only compiled once.
async function render(source, values) {
  compiled ??= WebAssembly.compileStreaming(fetch(WASM)).catch((e) => {
    compiled = null
    throw e
  })
  const module = await compiled
  const log = []
  const openscad = await createOpenSCAD({
    print: (s) => log.push(s),
    printErr: (s) => log.push(s),
    instantiateWasm(imports, done) {
      WebAssembly.instantiate(module, imports).then((instance) => done(instance, module))
      return {}
    }
  })
  openscad.FS.writeFile('/case.scad', source)
  const code = openscad.callMain(['/case.scad', '-o', '/out.stl', '--export-format', 'binstl', '--backend', 'Manifold', ...defines(values)])
  return { stl: code ? null : openscad.FS.readFile('/out.stl'), log }
}

onmessage = async ({ data: { source, values, parts } }) => {
  try {
    const results = []
    for (const part of parts) {
      const result = await render(source, { ...values, part })
      results.push(result)
      if (!result.stl) break
    }
    postMessage({ results })
  } catch (e) {
    postMessage({ error: String(e?.message ?? e) })
  }
}
