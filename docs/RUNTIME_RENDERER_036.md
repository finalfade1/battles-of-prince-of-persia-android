# Generic runtime integration 036 — cumulative renderer 030, stable frontend

## Decision and lineage

Install only the validated generic software renderer from 027–030 onto the
archived 026 generic runner. Candidate 031 is deliberately excluded. This
does not recreate, build, distribute, or execute title code or assets.

- 026 stable base: `4fcfe6f0c44a4d9134bbebcca7b51c1921a05528`.
- Validated cumulative renderer 030: `b5b226d27701bcc0cc1d6b505a99189ab5877ae0`.
- Recovered 033 lab/source: `ea4fa9c1e3fbbc16fd38c649a5b34d53a95c6352`.
- Generic source archive SHA-256: `fbf7add62fe37bc5041be3a0d8559f7db21a30fac099916b2c7695b98252e2ca`.

The integrator promotes the 027 scanline schedule, 028 exact raster setup,
029 demand-driven readiness fence and 030 opaque Z-buffer interior fast
path as a single known renderer state. It deliberately does not apply the
027 frontend/audio changes or either 033 pacing experiment. 029 is already
part of 030; it is not a second patch on top of 030.

The recovered 033 128-scenario virtual model passed its conservation checks,
but all three pacing alternatives increased aggregate missing samples:
280,315 control versus 300,439 cadence-only, 296,469 display-only and 304,102
combined. Aggregate simulated post-burst playback pause also increased for
all three. These are synthetic results, not real audio playback measurements.
Preserve the stable 026 audio behavior rather than choosing a model policy
that improves one metric at the expense of sound. An independent pacing
trial can be considered only after a real workload A/B with the renderer
as the sole variable.

## Apply to the generic runner

On an unpacked generic runner from the pinned archive (no game data required):

```sh
python3 tools/apply_nds_renderer_036.py --runner-root /path/to/runner --dry-run
python3 tools/apply_nds_renderer_036.py --runner-root /path/to/runner
python3 tools/apply_nds_renderer_036.py --runner-root /path/to/runner --check
```

The default native header path is this branch's `native/`. The optional
`--native-root` option can supply an alternate directory, but both header
digests must match. Only the following generic files may change:

- `vendor/melonds/GPU3D_Soft.cpp`
- `vendor/melonds/GPU3D_Soft.h`
- `vendor/melonds/NdsScanlineSchedule.h`
- `vendor/melonds/NdsScanlineFence.h`

The integrator recognizes exact paired source/header digests for each known
026, 027, 028, 029 and complete 030 renderer. It refuses foreign/mixed source,
031, conflicting helper headers or symlinks. All transformations and header
checks are staged before writing; each file is replaced atomically, with
rollback on normal exceptions. A process or machine crash mid-transaction may
leave a mixed state; restore the generic source from a clean archive, then
apply again. Repeat application to a fully integrated state is a no-op. The
original frontend, audio, game state handling, save format, signatures, and
launcher are outside its scope. No renderer test accessors or logging
macros are added to this production-shaped source.

## Validation

```sh
python3 tools/test_nds_renderer_036.py --runner-root /path/to/pristine/runner
```

The integration tests exercised every exact source stage, dry-run, strict
verification, idempotence, foreign/mixed inputs, symlink and helper conflict
rejection, simulated write failure rollback, and preservation of unrelated
files. The transformed renderer passed host C++17 syntax checking without
test-only macros. The archived generic frontend compared byte-identical.

The existing 033 synthetic parity suite was also rebuilt using only the
generic renderer source and reproduced the same 840 frame pairs,
247,726,080 compared color/attribute/depth words across both layers,
digest `8903e3508e85ee47`, and 96-generation / 3,072-request scanline
fence test (no-consumer wake count zero).

See `validation/runtime-perf/renderer-036-integration.txt`.
These tests do not establish physical Android performance, actual frame
cadence, complete runtime correctness, or sign/update compatibility of any
built application. No Android APK or game executable was generated; this is
a generic source integration candidate, not a release.

## Next evaluation

Use the same real-workload checkpoint/conditions on a maintained generic
runtime, with only the renderer candidate changed. Preserve the stable audio
mode and all original saves. Compare frame gaps p95/p99, long-gap frequency,
CPU residency, output underruns, and emulated versus display-frame counts.
Do not promote 031 or pacing changes from their synthetic metrics.

## Licensing

The source transforms and generic headers are derived from the repository's
existing 027–030 candidate scripts and the melonDS renderer integration.
The underlying melonDS renderer is GPL-3.0-or-later; retain upstream notices
and the corresponding source obligations. The 033 lab's GPL-3.0 license is
included in `tools/renderer036/LICENSE-GPL-3.0.txt`.

## Comprehensive lineage follow-up

See [the 036 audit](RUNTIME_AUDIT_036.md) for the preserved frontend/save
fixes, independent experiments, system-trace interpretation and direct
pristine-026-versus-exact-integrated-030 parity test. Ordinary baseline
builds do not automatically apply the opt-in integration; run the
integrator and its strict verification explicitly on the generic runner.

## Production generic video bridge gate

The [bridge compatibility gate](RUNTIME_BRIDGE_036.md) compiles the actual
generic software video pipeline for pristine 026 and exact 036 separately,
runs upstream video-state checks and validates bidirectional graphics-device
checkpoint restoration and scanline readback. It is a host integration
check, not a new Android diagnostic or game package. The gate is automated
on this branch by the generic bridge workflow.
