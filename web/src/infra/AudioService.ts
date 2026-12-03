// Procedural Web Audio API sound synthesizer (zero external audio files required).
// Subscribes cleanly to GameEvents just like Farm一测's AudioService.

export class AudioService {
  private ctx: AudioContext | null = null;
  private muted = false;
  private comboCount = 0;
  private lastCollectMs = 0;

  isMuted(): boolean {
    return this.muted;
  }

  toggleMute(): boolean {
    this.muted = !this.muted;
    return this.muted;
  }

  private ensureContext(): AudioContext | null {
    if (this.muted) return null;
    if (!this.ctx) {
      const AC = window.AudioContext || (window as unknown as { webkitAudioContext: typeof AudioContext }).webkitAudioContext;
      if (AC) this.ctx = new AC();
    }
    if (this.ctx && this.ctx.state === 'suspended') {
      void this.ctx.resume();
    }
    return this.ctx;
  }

  private tone(
    freq: number,
    endFreq: number,
    duration: number,
    type: OscillatorType,
    volume: number,
    delay = 0
  ): void {
    const ctx = this.ensureContext();
    if (!ctx) return;
    const t0 = ctx.currentTime + delay;
    const osc = ctx.createOscillator();
    const gain = ctx.createGain();
    osc.type = type;
    osc.frequency.setValueAtTime(freq, t0);
    if (endFreq !== freq) {
      osc.frequency.exponentialRampToValueAtTime(Math.max(40, endFreq), t0 + duration);
    }
    gain.gain.setValueAtTime(0.0001, t0);
    gain.gain.linearRampToValueAtTime(volume, t0 + 0.012);
    gain.gain.exponentialRampToValueAtTime(0.0001, t0 + duration);
    osc.connect(gain);
    gain.connect(ctx.destination);
    osc.start(t0);
    osc.stop(t0 + duration + 0.02);
  }

  playClick(): void {
    this.tone(540, 720, 0.06, 'triangle', 0.12);
  }

  playDispatch(): void {
    this.tone(240, 480, 0.14, 'triangle', 0.14);
    this.tone(360, 620, 0.12, 'sine', 0.09, 0.04);
  }

  playBlocked(): void {
    this.tone(170, 120, 0.13, 'sawtooth', 0.10);
    this.tone(145, 105, 0.11, 'square', 0.06, 0.06);
  }

  playCollect(): void {
    const now = performance.now();
    if (now - this.lastCollectMs < 480) {
      this.comboCount = Math.min(10, this.comboCount + 1);
    } else {
      this.comboCount = 0;
    }
    this.lastCollectMs = now;
    // Pentatonic ascending pop for juicy harvest feel
    const scale = [523.25, 587.33, 659.25, 783.99, 880.0, 1046.5, 1174.66, 1318.5, 1567.98, 1760.0, 2093.0];
    const f = scale[this.comboCount % scale.length];
    this.tone(f * 0.92, f * 1.15, 0.09, 'sine', 0.14);
  }

  playRefill(): void {
    this.tone(340, 240, 0.12, 'sine', 0.07);
  }

  playFullLeave(): void {
    this.tone(523.25, 659.25, 0.10, 'triangle', 0.13, 0);
    this.tone(659.25, 783.99, 0.10, 'triangle', 0.13, 0.07);
    this.tone(783.99, 1046.5, 0.18, 'sine', 0.15, 0.14);
  }

  playUfo(): void {
    this.tone(420, 920, 0.28, 'sine', 0.12);
    this.tone(620, 1240, 0.24, 'triangle', 0.08, 0.08);
  }

  playRocket(): void {
    this.tone(700, 180, 0.22, 'sawtooth', 0.11);
    this.tone(220, 90, 0.20, 'triangle', 0.15, 0.10);
  }

  playShuffle(): void {
    [440, 554, 659, 880].forEach((f, i) => this.tone(f, f * 1.04, 0.09, 'triangle', 0.10, i * 0.05));
  }

  playWin(): void {
    const notes = [523.25, 659.25, 783.99, 1046.5, 1318.5];
    notes.forEach((f, i) => this.tone(f, f, 0.22, 'triangle', 0.14, i * 0.09));
  }

  playFail(): void {
    const notes = [392.0, 349.23, 311.13, 261.63];
    notes.forEach((f, i) => this.tone(f, f * 0.96, 0.22, 'sawtooth', 0.08, i * 0.12));
  }
}
