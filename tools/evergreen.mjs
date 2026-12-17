// Export the themes/Evergreen folder as WFY1, then run
// node tools/evergreen.mjs Evergreen.wfy > firmware/Wolfy/Evergreen.h
import { readFileSync } from 'node:fs'

const bytes = readFileSync(process.argv[2])
if (bytes.length !== 52324 || bytes.toString('ascii', 0, 4) !== 'WFY1') {
  throw new Error('Expected a Wolfy Theme v1 export')
}

// Preserve the WFY1 metadata. Reduce pairs of accent/transparent pixels
// to one bit per pixel, with the first pixel in the low bit of each word.
const words = []
let word = 0
for (let i = 96; i < bytes.length - 4; ++i) {
  const high = bytes[i] >> 4
  const low = bytes[i] & 15
  if (![0, 4].includes(high) || ![0, 4].includes(low)) {
    throw new Error('Evergreen must use only transparent pixels and accent')
  }
  const shift = (i % 16) * 2
  word |= ((high >> 2) | (low >> 1)) << shift
  if (shift === 30) {
    words.push(word >>> 0)
    word = 0
  }
}

function array(type, name, values, columns) {
  console.log(`inline constexpr ${type} ${name}[] = {`)
  for (let i = 0; i < values.length; i += columns) {
    const row = values.slice(i, i + columns)
    console.log('    ' + row.map(n => n ? '0x' + n.toString(16) : '0').join(', ') + ',')
  }
  console.log('};\n')
}

console.log(`// Generated from themes/Evergreen by tools/evergreen.mjs
#pragma once

#include <stdint.h>

namespace wolfy::theme::detail {
`)
array('uint8_t', 'evergreenHeader', [...bytes.subarray(0, 96)], 12)
array('uint32_t', 'evergreenArt', words, 10)
console.log('} // namespace wolfy::theme::detail')
