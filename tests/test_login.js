// Checks the update login in OpenBadge Studio against known answers. Run with node.
const s = require('fs').readFileSync(__dirname + '/../studio/update.js', 'utf8')
const vectors = [
  ['4420823cfde6f1c26b30f90ec7dd01e4', '4a59deec387200d944b251ab58280d7b'],
  ['887534a20f0b0d04c36ed80e71e0fd77', 'b73707344b72d3ecaf3a248cb07d03f4'],
  ['b07670eb940bd5335f973daad8619b91', 'd7aa7ef6af34f5dee062d3944681e121'],
  ['ffc911f57cced458bbbf2ce03753c9bd', '1f1f3bffcc9e1e2ce685d30fd9cbe448'],
  ['fa0ff0169dc9575674066676cfb0b4eb', 'fa118b272d6777879cd747e52c65b2d6'],
  ['8902c44269da1cf6ba66d3f8b6d4b100', '9d80f6b40b072c25fac3f4457300b8d0'],
]
const cipher = new Function(s.slice(s.indexOf('const hex='), s.indexOf('const same=')) + ';return h=>Buffer.from(cipher(hex(h))).toString("hex")')()
const bad = vectors.filter(([a, b]) => cipher(a) !== b).length
console.log(bad ? `FAIL: ${bad} of ${vectors.length}` : 'studio login: all checks passed')
process.exit(bad ? 1 : 0)
