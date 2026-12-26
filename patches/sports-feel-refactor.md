# Sports-Feel Refactor (`index.html`)

## Status & Asset Findings
- Checked `main` (`e46e6a77d483a8e204a738acffc2e4473417503d`) and branches/PRs:
  - Commit `c91762d282dc25db4559f9b3eb3860e617a118d6` does **not** exist in `Rise4math/featherblade`.
  - `assets/sprites/player.webp` and `assets/sprites/opponent.webp` are **not** present on `main` (root contains `.github/`, `2`, `3.html`, `AGENTS.md`, `docs/`, `index.html`, `ios/`).
  - Existing 3D Q-style skeletal character rendering (`drawBadmintonStickman`) is preserved intact, and `GameState.spritesEnabled` respects `?sprites=0`.
- Because `index.html` is ~374 KB (7,580 lines), the full patched `index.html` and exact unified diff `sports-feel-refactor.patch` (verified byte-for-byte via `git apply`) are delivered directly as downloadable artifacts alongside this Draft PR. Apply locally with:
  ```bash
  git apply sports-feel-refactor.patch
  ```

## Summary of Changes in `index.html`
1. **Safety & Physics Wiring**
   - Guarded `visObj` in `drawBadmintonStickman` against missing/null values and `Number.isFinite` checks on `visObj.targetX - visObj.x` / `visObj.targetY - visObj.y` to prevent `NaN` velocities.
   - Added `speedRatio` (normalized drag derivative × shot speed) to `evaluateShuttle3D(sh, u)` and wired it to shuttle ribbon trail length, width, opacity, and dynamic color temperature (cool cyan-white → gold → crimson-amber).
2. **Three-Ring Diegetic Feedback**
   - **Ground landing ring (Rocket League clarity)**: Fixed outer boundary ellipse + shrinking inner progress ellipse tracking exact time-to-land for both incoming defense and in-flight shuttle trajectories, turning gold in the sweet-spot window.
   - **Player early-positioning charge ring (Mario Tennis / TopSpin rhythm)**: Radial charge arc hugging the player's feet that fills while standing inside the landing reach circle during `ai_incoming` (emerald → gold) and grants a subtle speed boost (`+14%` max) + sweet-spot feedback on return.
   - **Sweet-spot contact flash & dual-wave ring burst**: Local radial additive `contactFlash` and dual-ring shockwave (`perfect`, `smash`, `finisher`).
3. **Juice & Shot-Type Differentiation (Windjammers)**
   - Added `triggerContactJuice` coordinating 2–4 frame hitstop (`32ms` drive / `48ms` smash / `62ms` sweet-spot), decaying micro canvas screen-shake (`shakeAmp`), and directional feather/spark burst particles (`spawnDirectionalBurst` with elongated feather shards).
   - Added `SoundEngine.getShotAudioProfile` and `SoundEngine.playShot(shotType, rallyCount)` with distinct waveforms/envelopes/noise transients per shot type (`drop`/`net`, `clear`/`lift`, `drive`, `smash`) plus subtle rally-count pitch escalation (capped at `+28%`). Routed `playHit` cleanly through it.
   - Reset `earlyCharge`, `rallyHits`, `contactFlash`, and `shakeAmp` cleanly in `scorePoint`.
4. **Court Visual Hierarchy & Readability**
   - Updated cached arena and court gradients in `resizeCanvas()` to a cohesive low-saturation warm dark arena surround and matte slate-teal broadcast court floor with subtle horizontal sheen bands and an overhead stadium spotlight vignette (`spotlightGradCache`) so the pure-white shuttle and characters pop clearly.

## Verification
- `node --check work/inline_0.js` (extracted inline `<script>` from patched `index.html`): **PASS**
- Pure-logic Node smoke checks:
  - `evaluateShuttle3D` returned finite `{ cx, cy, z, yMeters, speedRatio }` across `u ∈ {0, 0.25, 0.5, 0.75, 1.0}` for `high`, `drop`, `drive`, `smash`, with `smash` `speedRatio` (1.000) > `drop` `speedRatio` (0.668).
  - `SoundEngine.getShotAudioProfile` verified 4 distinct shot profiles (`clear:triangle/690Hz`, `drive:triangle/860Hz`, `drop:sine/520Hz`, `smash:sawtooth/210Hz`).
  - Verified `git apply --check` and byte-for-byte roundtrip match of `sports-feel-refactor.patch` against `main`'s `index.html`.
- **Not tested in VM**: Live browser canvas rendering/audio playback and 60fps mobile feel check (manual browser test recommended after applying the patch).
