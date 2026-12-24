# 0.29.1 - Moki Studio becomes a mastering studio

Press **Tab** in Moki Studio (or the **Mastering** button) to swap the track lanes for the mastering
rack. Everything you hear and everything Mix down writes goes through this chain:

    Input gain > Low cut > 5-band EQ > 3-band compressor > Stereo width > Limiter > Dither

Mastering works on a song you recorded in Moki Studio, or on a finished mix from anywhere:
**Open WAV to master** brings in a stereo WAV file (from B: or C:), puts its left channel on track 1
(panned hard left) and its right on track 2 (hard right), so it plays exactly as it was, and turns
the chain on.

## The top strip
| Control | What it does |
|---|---|
| **Mastering: on / off** (key **B**) | the whole chain in or out. Flip it while playing to compare before and after |
| **◀ preset ▶** | Flat, Gentle polish, Punchy, Warm, Bright and airy, Loud, Voice and podcast. "Custom" once you change something |
| **◀ target ▶** | the loudness to aim for: -23 (TV), -18, -16 (podcast), **-14 (streaming, the default)**, -11, -9 (CD), -8 LUFS |
| **Match loudness** | plays the whole song through the chain (silently, a few seconds) and sets the limiter gain so the song lands on the target. A few passes, because a limiter doesn't answer in a straight line |
| **Open WAV to master** | see above. A song with unsaved changes asks first |

## Equalizer
Five bands: a low shelf, three bells (Q 0.3 to 8) and a high shelf, each ±12 dB in 0.5 dB steps,
from 20 Hz to 20 kHz in twelfth-of-an-octave steps; plus a **Low cut** (off, 20 to 120 Hz, 12 dB per
octave) to take out rumble. Since 0.29.8 each band's gain is an **upright fader**, like a mixing
desk: drag it up to boost, down to cut (+12 at the top, 0 in the middle, -12 at the bottom).
Ctrl+click puts it back to 0; the mouse wheel moves it half a dB. Under each fader are the band's
frequency and its Q (how wide it is).

## Compressor, 3 bands
The sound is split at two crossovers (Low/mid, Mid/high; Linkwitz-Riley, so with nothing compressed
the bands add back up perfectly flat) and each band has its own Threshold (-40 to 0 dB), Ratio (1:1
to 20:1, with a soft 6 dB knee), Attack (0.1 to 100 ms), Release (10 ms to 2 s) and Makeup gain.
"Cut by" shows how much each band is being turned down right now. **S** plays one band alone.
The graph shows each band's curve: level in against level out.

## Limiter and output
| Control | |
|---|---|
| Input | -12 to +12 dB, before everything (Match loudness lowers it when a song is already too loud) |
| Width | 0 % (mono) to 200 %; 100 % is unchanged. Works on the sides only, so mono stays mono |
| Limiter gain | 0 to +24 dB into the limiter: this is what makes a master loud |
| Ceiling | -6 to 0 dB: nothing gets past it. -1 dB (the default) leaves room for MP3 and streaming encoders |
| Release | how fast the limiter lets go, 10 ms to 1 s |
| Dither | adds a whisper of noise when the 24-bit-plus chain is rounded to 16 bits, so quiet fades stay smooth |

The limiter looks 2 ms ahead, so it turns down before a peak arrives instead of clipping it. It is
a brickwall: the tests drive noise 12 dB into it for ten seconds and nothing passes the ceiling.

## Meters
- **Loudness** in LUFS (EBU R128 / ITU BS.1770: the measure streaming services use). The big
  number is the **integrated** loudness since you pressed Play (green when within 1 LU of the
  target); "Now" is the last 0.4 s, "3 s" the last three seconds.
- **Peak**: the loudest sample since Play.
- **Limiter** and each compressor band: how much they are turning down.
- **Last 30 s**: loudness over time, with the target band in green.

## Controls
- Drag a slider; **Ctrl+click** puts it back to where it started; the **mouse wheel** moves it one
  step (Shift+wheel: five).
- **Tab** switches between the tracks and the rack; **B** is mastering on/off; Space plays as always.
- **Mix down** (Ctrl+E) writes the master ("Master to WAV file") and says how loud it came out. The
  limiter's 2 ms lookahead is taken off the front, so the file starts exactly where the song does.
- Everything is saved with the song (two lines in SONG.MST). Older songs open with mastering off.
- While **recording**, the chain is left out, so what you play along to has no delay. It's back as
  soon as you stop.

## Behind it
`apps/studio/master.hpp` is the whole chain, in whole numbers like the rest of MOKI 64 (the kernel
has no floating point): biquad filters with 28-bit fractions and error feedback, filter design in
56-bit fixed point, levels in log2 form. `tests/studio_master.cpp` checks it against a floating-point
reference: filter coefficients within 3 parts in 100 million, the crossover bands flat within
0.0002 dB, the compressor's curve, the limiter's ceiling and timing, and the loudness meter against
the EBU's own test cases (a stereo 1 kHz tone at -23 dBFS reads -23.0 LUFS). It runs about 25 to 150
times faster than real time. `apps/studio/mastering.inc` is the screen.

Back to 0.29.0: `bash rollback-to-0.29.0.sh` (your songs stay; mastering lines in them are ignored).
