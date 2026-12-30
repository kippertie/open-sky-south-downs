"""Balance the film score, the cockpit mixer and passing water at 48 kHz."""
from pathlib import Path
import sys
import numpy as np
from scipy.io import wavfile

RATE = 48000
def audio(path, seconds):
    rate, raw = wavfile.read(path)
    assert rate == RATE and raw.dtype == np.int16 and raw.shape == (seconds * rate, 2)
    return raw.astype(np.float32)/32768

def combine(score, water, cockpit, output):
    mix = audio(score,180)
    tide = audio(water,21)
    cabin = np.fromfile(cockpit,'<f4').reshape(-1,2)
    assert len(cabin) == 44*RATE and np.isfinite(cabin).all()

    def cue(sound, start, end, offset, gain, attack, release):
        lo, hi, first = [round(second*RATE) for second in (start, end, offset)]
        n = hi-lo
        t = np.arange(n, dtype=np.float32)/RATE
        f = np.clip(np.minimum(t/attack, (n/RATE-t)/release), 0, 1)
        ramp = (f*f*(3-2*f)*10**(gain/20))[:,None]
        mix[lo:hi] += sound[first:first+n]*ramp

    # Aircraft and wind are aligned to the simulator's own 120 Hz clock.
    # The cut from the runway to the climb skips 5.8 seconds of tow time.
    cue(cabin, 27.72, 32.10, 16.92, -24.3, .72, .21)
    cue(cabin, 31.88, 36.40, 26.88, -24.2, .26, .66)
    cue(cabin, 71.88, 76.14, 35.88, -10.7, .41, .45)
    cue(tide, 107.55, 128.55, 0., 11.4, 1.4, 1.3)
    cue(cabin, 127.74, 131.78, 35.98, -15.5, 1.05, .80)
    cue(cabin, 143.85, 148.3, 35.85, -12.1, .8, .7)

    peak = float(np.max(abs(mix)))
    assert peak < .59 and not Path(output).exists(), peak
    wavfile.write(output,RATE,np.rint(mix*32767).astype(np.int16))
    print(f'180 s | mix peak {20*np.log10(peak):.2f} dBFS before final gain')

if __name__ == '__main__':
    combine(*sys.argv[1:])
