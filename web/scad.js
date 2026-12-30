// Reads the options of an OpenSCAD file from its Customizer comments, so the
// Case page and OpenSCAD itself always offer the same ones.

function parseSpec(text, value) {
  const items = text.split(',').map((s) => s.trim())
  const range = items.length === 1 && items[0].split(':').map(Number)
  if (range && range.length > 1 && range.every((n) => !Number.isNaN(n))) {
    return range.length === 3 ? { type: 'number', min: range[0], step: range[1], max: range[2] } : { type: 'number', min: range[0], max: range[1] }
  }
  return {
    type: 'choice',
    options: items.map((item) => {
      const [key, ...label] = item.split(':')
      return { value: typeof value === 'number' ? +key : key.trim(), label: label.join(':').trim() || key.trim() }
    })
  }
}

export function parseScad(source) {
  const groups = []
  let help = ''
  for (const line of source.split('\n')) {
    const group = line.match(/^\/\* \[(.+)\] \*\/$/)
    if (group) {
      if (group[1] === 'Hidden') break
      groups.push({ name: group[1], params: [] })
    }
    const comment = line.match(/^\/\/ (.+)$/)
    const setting = line.match(/^(\w+) = (.+?);(?:\s*\/\/ \[(.+)\])?$/)
    if (setting && groups.length) {
      const [, key, json, spec] = setting
      const value = JSON.parse(json)
      const type = Array.isArray(value) ? 'numbers' : typeof value === 'boolean' ? 'bool' : 'number'
      groups.at(-1).params.push({ key, value, help, ...(spec ? parseSpec(spec, value) : { type }) })
    }
    help = comment ? comment[1] : ''
  }
  return groups
}

// Arguments for the openscad command
export const defines = (values) => Object.entries(values).flatMap(([key, value]) => ['-D', `${key}=${JSON.stringify(value)}`])

// What OpenSCAD said: the reason it stopped, or the lines the file prints
export function readLog(lines) {
  const failed = lines.map((l) => l.match(/failed: "(.+?)" in file/)?.[1]).find(Boolean)
  const error = failed ?? lines.find((l) => l.startsWith('ERROR'))
  return { error, notes: lines.map((l) => l.match(/^ECHO: "(.+)"$/)?.[1]).filter(Boolean) }
}

// Values of a preset in theremidi.json, which OpenSCAD stores as text
export const presetValues = (preset) => Object.fromEntries(Object.entries(preset).map(([k, v]) => [k, /^(true|false|-?[\d.]+)$/.test(v) ? JSON.parse(v) : v]))
