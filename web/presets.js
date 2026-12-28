// Each preset changes only the settings it names.
const BASE = { note_mode: 0, bend_range: 48, bend_rpn: 2, mpe: 0, channel: 1, vol_cc: 11, vol_hires: 0, at_mode: 0, snap: 0, legato: 0, m1_src: 0, m2_src: 0, m3_src: 0 }

export const PRESETS = [
  { name: 'Real theremin', about: 'One note, bent ±48 semitones. For synths that let you set a wide bend range.', values: BASE },
  { name: 'Synth with ±24 bend', about: 'Still seamless over three octaves.', values: { ...BASE, bend_range: 24 } },
  { name: 'Synth with ±12 bend', about: 'Restarts the note on glides wider than an octave.', values: { ...BASE, bend_range: 12 } },
  { name: 'MPE synth', about: 'Volume also goes to pressure, pitch position to CC 74.', values: { ...BASE, mpe: 1, at_mode: 1, at_src: 1, m1_src: 2, m1_cc: 74, m1_min: 0, m1_max: 127 } },
  { name: 'Pitch corrected', about: 'Leans toward the notes of the chosen scale and still glides.', values: { ...BASE, snap: 60 } },
  { name: 'Separate semitones', about: 'For synths and samplers with no useful pitch bend.', values: { ...BASE, note_mode: 1 } },
  { name: 'Controllers only', about: 'No notes. Pitch position on CC 1, volume on CC 11.', values: { ...BASE, note_mode: 2, m1_src: 2, m1_cc: 1, m1_min: 0, m1_max: 127 } }
]
