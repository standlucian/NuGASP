# Run-by-Run (AR) Performance Roadmap

Status as of **v2.1.7** (2026-12-11). Goal: make the Run-by-Run Manager's batch calibration (Pass 1 single-run
tracking + Pass 2 chunked) fast enough to rerun freely while tuning anchors and settings, without changing a
single result.

## Where we are

| | v2.1.6 | v2.1.7 |
|---|---|---|
| Full calibration (G0: 93 runs × 25 det × 64k ch, 6 anchors, both passes) | 22–27 s | 12.5–13 s |
| Spectrum reading (Pass 1) | ~1 s (value-by-value) | 0.3 s (bulk read) |
| SNIP continuum (Pass 1) | ~9 s (all 65 536 channels) | 0.75 s (used range only) |
| Coupled bound fit (Pass 1) | ~9.4 s, ~4 ms/fit | unchanged — **83 % of the time** |

Done in v2.1.7:
- `ReadSpectrumData` reads a binary spectrum in one bulk read (`SpectrumImportDialog.cxx`).
- `computeSnipContinuum(spectrum, m, maxUsedChannel)` only computes up to the channel limit plus the SNIP
  reach `3 + m(m+1)/2 + 2 (+16)`; `RunByRunEngine::batchChannelLimit()` derives the limit from the tracked
  centroids and the bound fit's parameter limits. Bit-identical results (verified, see below).
- Per-stage timers in both passes; print with `NUTRACKN_RBR_TIMING=1`.
- `tools/rbr_bench/`: headless driver + SNIP regression test.

All results were verified **byte-identical** to v2.1.6 on G0 for 5 configurations (default, quadratic,
expected FWHM 5/8/12) — 4 650 results each, every coefficient, uncertainty, χ², centroid, FWHM and area.

## Next: multithread the engine over detectors

Detectors are independent in both passes (each reads only `m_config`, and in Pass 2 its own Pass 1
trajectory); runs within a detector must stay sequential (tracking). Expected: fit time divided by
~min(cores, detectors) — a full calibration in ~1–2 s on a 20-core machine.

Facts already established (no need to re-check):
- The GUI does not depend on signal order: `RunByRunManager::onRunProcessed` writes cell
  `(runIndex, detId - detStart)`; `onDetectorFinished` is empty; `onDetectorStarted` only sets status text.
  Trajectories are looked up by `detectorId` everywhere (two `.back()` uses at ~L4569/L4661 follow a push).
- The batch fit path uses no `TH1`/`TF1` (`fitAnchorPeak` is only called from the GUI thread).
- ROOT risks: `Factory::CreateMinimizer("Minuit2")` goes through the plugin manager (Minuit2 is not linked
  directly); the `"Minuit"` (TMinuit, global `gMinuit`) fallbacks are not thread-safe; GUI refits create
  `TH1`s while a batch runs.
- Qt Concurrent is not linked — use `std::thread`, no build-system change.

Steps:
1. **ROOT thread safety.** `ROOT::EnableThreadSafety()` in `main()` before any ROOT object. In
   `RunByRunEngine::run()` create one Minuit2 minimizer on the calling thread first (pre-loads the plugin);
   if Minuit2 is unavailable, run with one thread.
2. **Refactor, no threads (separate commit).** Extract `processDetectorSingle(detId, ctx)` and
   `processDetectorChunked(detId, ctx)` returning `DetectorTrajectory`; shared read-only inputs in a context
   struct; totals/progress in `std::atomic<int>`. Verify bit-identical with `rbr_bench` before moving on.
3. **Worker pool.** `nThreads = min(QThread::idealThreadCount(), nDets)` with an override (env var) to force
   1. Atomic next-detector counter; results into pre-sized slots by detector index + a "started" flag;
   compact in detector order at the end. Cancel: running detectors keep partial results, unstarted ones are
   omitted (as today, but several detectors may be partial). Signals emitted from workers are queued
   automatically; `batchFinished` once after join.
4. **GUI text.** Status becomes aggregate ("Aligning N detectors in parallel — k / total spectra");
   progress from the atomic counter. Check double-click refit during a running batch.
5. **Verify.** 1-thread vs N-thread dumps must be byte-identical (results are order-independent); also vs
   the v2.1.7 reference. Test cancel mid-batch, refit during batch. Report 1 vs N timings. The timers'
   `StageTimer` is per pass — make it per-thread and sum, or report wall time only.

## Smaller items noticed along the way

- **Locale and number parsing:** `QApplication` sets the C locale from the environment (Romanian = decimal
  comma), so `atof`/`strtod`/`std::stod` on "3.5" return 3. Audit NuTrackN for these calls on user/file
  input; use `QString::toDouble`/`QLocale::c()` or `std::from_chars`. (Found via the bench driver, not yet
  checked in the app.)
- After threading, the remaining single-thread cost is the fit itself (~4 ms, three Minuit2 passes per
  spectrum); profiling `CoupledBoundFCN::DoEval` would be the next lever if ever needed.
- G1 run series has a different gain (strongest peak ~ch 1831) — not usable with `peaks.dat` at 1 keV/ch.

## How to verify (bench workflow)

Test data is local only (git-ignored): `NuTrackN/seqRuns/` (G0.*: 25 det × 64k int32, 1.0 keV/ch, 93 runs)
and `NuTrackN/peaks.dat` (6 anchors, 200.61–1054.32 keV).

```bash
cd NuTrackN && make -j8
tools/rbr_bench/build.sh /tmp/rbr_bench            # builds rbr_bench + snip_test from current .o files
/tmp/rbr_bench/snip_test                            # expect "0 mismatches"
NUTRACKN_RBR_TIMING=1 QT_QPA_PLATFORM=offscreen \
  /tmp/rbr_bench/rbr_bench seqRuns G0 peaks.dat /tmp/new.txt 3.5 0   # args: fwhm, quadratic
```

**Reference build of an older engine** (to compare bit-exactly against a tagged version, e.g. v2.1.7):

```bash
R=/tmp/rbr_ref; mkdir -p $R/inc
git show v2.1.7:NuTrackN/Sources/RunByRunEngine.cxx > $R/engine.cxx
git show v2.1.7:NuTrackN/Include/RunByRunEngine.h   > $R/inc/RunByRunEngine.h
# compile $R/engine.cxx with -I$R/inc placed before -IInclude (flags as in build.sh), then link
# rbr_bench.o + engine.o + all NuTrackN .o except main.o and RunByRunEngine.o.
# If the GUI objects reference engine symbols the old version lacks, add a stub .cxx defining them
# with std::abort() (the headless driver never calls GUI code).
/tmp/rbr_ref/rbr_bench seqRuns G0 peaks.dat /tmp/old.txt 3.5 0
cmp /tmp/old.txt /tmp/new.txt && echo IDENTICAL
```

Run comparisons for several configurations (`3.5 0`, `3.5 1`, `5 0`, `8 0`, `12 0`). Timings are noisy
(±30 %); compare old/new back to back, each alone on the machine.
