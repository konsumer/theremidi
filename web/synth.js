// A theremin voice that listens to MIDI just like any other synth would. It
// obeys note, pitch bend, RPN 0 (bend range), CC 7 and CC 11, so what you hear
// is what the MIDI output really says.

// Relative strength of the harmonics. The valve voice is rich and slightly
// hollow, like an RCA; the solid-state voice is closer to a rounded triangle.
const VOICES = {
  valve: { harmonics: [1, 0.62, 0.42, 0.2, 0.16, 0.08, 0.06, 0.035, 0.025, 0.015], drive: 1.8, body: 7 },
  solid: { harmonics: [1, 0.22, 0.14, 0.04, 0.04, 0.012, 0.01], drive: 1.1, body: 3 },
  sine: { harmonics: [1], drive: 0, body: 0 }
}

const hz = (note) => 440 * 2 ** ((note - 69) / 12)

function shaper(drive) {
  const n = 1024
  const curve = new Float32Array(n)
  for (let i = 0; i < n; i++) {
    const x = (i / (n - 1)) * 2 - 1
    // the offset clips one side sooner, as a valve does
    curve[i] = drive ? (Math.tanh(drive * (x + 0.12)) - Math.tanh(drive * 0.12)) / Math.tanh(drive) : x
  }
  return curve
}

function room(ctx) {
  const length = ctx.sampleRate * 1.8
  const buffer = ctx.createBuffer(2, length, ctx.sampleRate)
  for (let c = 0; c < 2; c++) {
    const d = buffer.getChannelData(c)
    for (let i = 0; i < length; i++) d[i] = (Math.random() * 2 - 1) * (1 - i / length) ** 3
  }
  return buffer
}

export class Synth {
  constructor() {
    this.note = null
    this.bend = 8192
    this.range = 2
    this.rpn = null
    this.volume = 1
    this.expression = 1
  }

  get running() {
    return this.ctx?.state === 'running'
  }

  async start(voice = 'valve') {
    if (!this.ctx) {
      const ctx = (this.ctx = new AudioContext({ latencyHint: 'interactive' }))
      this.osc = ctx.createOscillator()
      this.drive = ctx.createWaveShaper()
      this.drive.oversample = '4x'
      this.body = [
        [520, 1.1],
        [1450, 1.6]
      ].map(([frequency, Q]) => new BiquadFilterNode(ctx, { type: 'peaking', frequency, Q, gain: 0 }))
      this.tone = new BiquadFilterNode(ctx, { type: 'lowpass', frequency: 3000, Q: 0.4 })
      this.amp = new GainNode(ctx, { gain: 0 })
      const wet = new GainNode(ctx, { gain: 0.16 })
      const reverb = new ConvolverNode(ctx, { buffer: room(ctx) })
      this.master = new GainNode(ctx, { gain: 0.3 })
      this.osc.connect(this.drive).connect(this.body[0]).connect(this.body[1]).connect(this.tone).connect(this.amp)
      this.amp.connect(this.master)
      this.amp.connect(reverb).connect(wet).connect(this.master)
      this.master.connect(ctx.destination)
      this.osc.start()
    }
    this.setVoice(voice)
    await this.ctx.resume()
    this.update()
  }

  stop() {
    return this.ctx?.suspend()
  }

  setVoice(name) {
    if (!this.ctx) return
    const { harmonics, drive, body } = VOICES[name]
    const imag = new Float32Array([0, ...harmonics])
    this.osc.setPeriodicWave(this.ctx.createPeriodicWave(new Float32Array(imag.length), imag))
    this.drive.curve = shaper(drive)
    this.body.forEach((f, i) => (f.gain.value = i ? body * 0.6 : body))
  }

  // Direct control, for playing with the mouse. Null note is silence.
  play(note, volume = 1) {
    this.note = note
    this.bend = 8192
    if (note !== null) this.expression = volume
    this.update()
  }

  handle([status, a, b]) {
    const kind = status & 0xf0
    if (kind === 0x90 && b) this.note = a
    else if (kind === 0x80 || kind === 0x90) {
      if (a === this.note) this.note = null
    } else if (kind === 0xe0) this.bend = a | (b << 7)
    else if (kind === 0xb0) {
      if (a === 7) this.volume = b / 127
      else if (a === 11) this.expression = b / 127
      else if (a === 101) this.rpn = b << 7
      else if (a === 100) this.rpn = (this.rpn & ~127) | b
      else if (a === 6 && this.rpn === 0) this.range = b
      else if (a === 120 || a === 123) this.note = null
      else return
    } else return
    this.update()
  }

  update() {
    if (!this.ctx) return
    const now = this.ctx.currentTime
    const on = this.note !== null
    if (on) {
      const f = hz(this.note + ((this.bend - 8192) / 8192) * this.range)
      // the oscillator never stops, so a new note must not slide from the old
      if (!this.sounding) this.osc.frequency.setValueAtTime(f, now)
      this.osc.frequency.setTargetAtTime(f, now, 0.004)
      this.tone.frequency.setTargetAtTime(Math.min(900 + f * 5, 12000), now, 0.01)
    }
    // squared, because hearing is not linear
    const level = on ? (this.volume * this.expression) ** 2 : 0
    this.amp.gain.setTargetAtTime(level, now, on ? 0.012 : 0.03)
    this.sounding = on
  }
}
