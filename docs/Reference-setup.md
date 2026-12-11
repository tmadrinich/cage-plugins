# Cage Reference — setup and use

A/B your mix against a reference with live loudness matching, LUFS / true-peak meters, a tonal-balance readout and a spectrum overlay.

**Your mix** = the plugin's main input. **Reference** = the side chain input (Spotify via BlackHole, or any track/bus in Logic).
The MIX path is never changed (only MONO touches it). Only the reference is gain-matched.

## One-time setup: get Spotify into Logic

1. Install **BlackHole 2ch** (free): https://existential.audio/blackhole/
2. Open **Audio MIDI Setup** → **+** → **Create Aggregate Device**. Tick your audio interface first, then **BlackHole 2ch**. Tick *Drift Correction* on BlackHole. Name it "Cage Aggregate".
   - BlackHole's two channels are the last two inputs of the aggregate (e.g. inputs 3–4 on a 2-input interface).
3. Logic → Settings → Audio → Input Device = **Cage Aggregate**. Output stays your interface.
4. Spotify → Settings:
   - **Normalize volume: off**
   - Audio quality: highest available (Lossless if your plan has it)
   - Spotify's volume slider: **100%**
   - Playback device = **BlackHole 2ch** (or set the Mac's sound output to BlackHole while you work).
   You will no longer hear Spotify directly. You hear it only through the plugin's REF button. That's the point.

## In each session

1. Put **Cage Reference** in the **last slot of the Stereo Out**, after any mix-bus or mastering plugins.
2. In the plugin header, open **Side Chain** and pick the BlackHole inputs (e.g. *Input 3+4*).
   - If your Logic version doesn't list inputs: make an audio track with input = BlackHole channels, input monitoring on, output = an unused bus (e.g. Bus 60). Then choose **Bus 60** as the side chain.
3. Play your song in Logic and the reference in Spotify at the same time. The header should read **REFERENCE LIVE**.
4. Hit **RESET METERS** once both are playing a chorus or other representative section. Integrated values need about 10 s to settle.
5. Flip **MIX / REF**. With **LOUDNESS MATCH** on, the reference is turned to the same loudness as your mix, so you judge tone and punch, not volume.

## Reading it

- **MIX - REF (Integrated)**: how much louder the reference master is. Before mastering, a gap of 6–10 dB is normal.
- **PLR (punch)**: true peak minus integrated. If your PLR is much lower than the reference's, you're crushing the dynamics.
- **Tonal balance bars**: loudness-matched energy per band. Amber "heavy" means your mix has more than the reference there; blue "light" means less. Within ±1.5 dB is green.
  - MUD heavy → cut 200–500 Hz on guitars/keys before touching the master.
  - BITE heavy → 2–5 kHz harshness, usually guitars or cymbals.
  - SUB/LOW off → kick/bass balance or the master's low end.
- **Correlation**: below 0 (red) means phase problems. Check in MONO.
- **REF TRIM**: nudges the reference level on top of the auto match (double-click to zero).

## Mastering targets (country/rock, streaming)

- Integrated: about -14 to -9 LUFS. Pick a level, then check PLR.
- True peak: ≤ -1.0 dBTP.
- PLR: keep it above about 8 dB if you want it to breathe.

## Safety

- The plugin always reopens on MIX.
- If the header shows **LISTENING: REFERENCE**, switch back to MIX before you bounce. Otherwise the bounce will contain the reference.
