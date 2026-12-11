# NuDelay v1.0.0

The ducking tempo delay by NuWorld Inc ("NuDelay by Nu Legacy").
Working name — pending Evelyn's clearance, internal use only.

It repeats the vocal in time with the song's tempo, and while the
singer is singing the echoes tuck themselves down out of the way; in
the gaps between phrases they bloom up. Lush delay that never muddies
the words. Behind the DELAY TRACE window: the real output history —
the phrase bright at the left, its repeats stepping right on the
tempo grid, and the real ducking curve glowing underneath.

Sonny's Dec 10, 2026 wording call: the feature labels read **DELAY
TRACE** and **DELAY ON** (not ECHO) — "Should be delayed. New delay."

## Parameters

| ID | Name | Range | Default |
|---|---|---|---|
| delayOn | Delay On | on/off | on |
| bypass | Bypass | on/off | off |
| sync | Sync | on/off | on |
| timeDivision | Time Division | 1/2, 1/2., 1/2T, 1/4, 1/4., 1/4T, 1/8, 1/8., 1/8T, 1/16, 1/16., 1/16T | 1/4 |
| timeMs | Time (free) | 5 … 2000 ms | 375 ms |
| manualBpm | Manual BPM | 40 … 240 BPM | 120 BPM |
| feedback | Feedback | 0 … 95 % | 35 % |
| ducking | Ducking | 0 … 100 % | 60 % |
| tone | Tone | −100 … +100 | −40 (Warm) |
| mix | Mix | 0 … 100 % | 30 % |
| output | Output | −12 … +12 dB | 0.0 dB |

## Engine design (choices where the face spec was silent)

- **Delay line** — one stereo circular buffer, 3.5 s max. TIME comes
  from SYNC (note division × session tempo) or free milliseconds
  (SYNC off). Session tempo is read from the host playhead every
  block; when the host reports none (standalone, bench), the
  **manualBpm** parameter is the fallback — it is host-automatable
  but deliberately not a face control; the face's SESSION TEMPO chip
  shows whichever tempo is in force. Delay-time changes crossfade
  between the old and new read taps over 256 samples, so tempo,
  division and SYNC moves never click. Effective delay is clamped to
  [16 samples, 3.5 s], so a 1/2 note at 40 BPM still fits the line.
- **Feedback** — the tone-filtered tap is written back scaled by
  FEEDBACK %. At 0 there is exactly one repeat (bench 5b); at the
  35 % face default each repeat lands ≈ 0.35× the one before (5a).
- **Ducking** — a detector follows the DRY input (attack ~5 ms,
  release ~120 ms). Duck depth grows above a −24 dBFS threshold:
  duck dB = −min(0.12 × DUCKING %, 0.9 × over-threshold dB), so the
  60 % face default ducks up to −7.2 dB (bench 6a) and 100 % up to
  −12 dB. The duck gain is smoothed fast down (~10 ms) and slow up
  (~250 ms) — repeats dip under the phrase and bloom in the gaps
  (6b). The dry voice is never touched.
- **Tone** (repeats only) — below centre a lowpass IN the feedback
  loop closes from ~19 kHz (centre) toward ~900 Hz (full Dark), so
  repeats darken as they step away; above centre a high shelf at
  6.5 kHz on the wet output lifts up to +6 dB (full Bright). The
  shelf sits out of the loop on purpose: loop gain can never exceed
  the FEEDBACK setting, so full Bright at FEEDBACK 95 cannot run
  away. Face words: Dark / Warm / Neutral / Bright / Brilliant
  (bench 7).
- **Mix law** — `out = dry + wet × MIX`, then the OUTPUT trim.
  MIX 0 is bit-exact dry at OUTPUT 0 dB (bench 8a); MIX 50 is half
  the wet level of MIX 100 (8b).
- **Latency — stated honestly: 0 samples.** The dry path is direct;
  `getLatencySamples()` returns 0 and bench check 2 measures the dry
  impulse at sample 0. The first repeat lands at exactly the delay
  time (bench 3/4, API-exact, audio within ±4 samples). DELAY ON off
  and host BYPASS are both bit-exact pass-through (1a/1b).
- **DELAY TRACE is the real signal**: the processor keeps a rolling
  2000 ms history (512 bins) of output peaks and duck gain, and the
  editor draws exactly that — the trace, repeat spacing and ducking
  curve track the actual audio and the actual session tempo, per the
  spec's build note.

## Build

JUCE 8 (shared dev-tree checkout), VST3 + Standalone, company
"NuWorld Inc", plugin code `NuDl`.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
```

## Harnesses (Tests/)

- `NuDelayTest` — Duke's bench (bypass / DELAY OFF bit-exact, latency
  0, tempo grid exact at six BPM/division points incl. dotted and
  triplet, free-time landing, feedback decay ratios, ducking depth
  and bloom, tone direction, mix law, soak, state roundtrip).
- `NuDelayShot <outDir>` — editor screenshots (live-sync.png /
  free-time.png / tempo-90-dotted.png / bypassed.png) from the real
  built editor, fed one vocal phrase so the trace, repeats and
  ducking curve are live.
