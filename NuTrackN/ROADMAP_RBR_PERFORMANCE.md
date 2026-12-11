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
1. ✅ **ROOT thread safety** (done, after v2.1.7). `ROOT::EnableThreadSafety()` in `main()` before
   `TApplication`; `RunByRunEngine::run()` creates one Minuit2 minimizer first (pre-loads the plugin) and
   sets `m_minuit2Available` — Step 3 must use one thread when it is false.
2. ✅ **Refactor, no threads** (done). `processDetectorSingle` / `processDetectorChunked(detId, ctx, cnt, tm)`
   return a `DetectorTrajectory`; read-only inputs in `PassContext` (`makePassContext()`), totals in
   `PassCounters` (atomics), timings in a per-detector `StageTotals` summed by the caller. Verified
   byte-identical to v2.1.7 (5 configurations) and identical signal tallies (counts, order hashes,
   progress, batch totals).
3. ✅ **Worker pool** (done). `runDetectors()` runs `processDetector*` on `workerCount()` threads
   (`QThread::idealThreadCount()`, capped at the detector count; 1 if Minuit2 is unavailable;
   `NUTRACKN_RBR_THREADS=n` overrides). The engine thread works too; results go into per-detector slots and
   are compacted in detector order; cancel skips unstarted detectors. G0 both passes: **12.6 s → 1.4 s**
   on 20 threads. Verified: byte-identical to the reference for 1/2/3/7/20/25/40 threads, 6 repeats and 5
   configurations; signal counts/totals identical (Pass 2 `progressHash` legitimately differs: some steps
   advance the counter without a progress signal); cancel at 1/300/1200/2300 runs with 1 and 20 threads —
   no crash, every partial trajectory is an exact prefix of the full one (`RBR_BENCH_CANCEL_AFTER=N`).
4. ✅ **GUI text** (done). With more than one thread the engine sends one aggregate status line
   ("Aligning 25 detectors on 20 threads: k / 2325 spectra"); one thread keeps the per-detector text.
   `onProgressUpdated` never moves the bar backwards and leaves "Cancelling..." in place after Cancel;
   `onDetectorStarted` no longer overwrites the status while detectors run in parallel.
   **Bug fixed on the way (present since before v2.1.7):** Pass 2 after a cancelled Pass 1 read past the end
   of a partial Pass 1 trajectory and crashed (reproduced with the v2.1.7 engine). Runs Pass 1 never
   reached now become INTERVENE with "Not processed in Pass 1 (calibration was cancelled)".
5. ✅ **Verify** (done, headless). `tools/rbr_bench/gui_test` drives the real dialog on a real
   `QMainCanvas`: full Pass 1 on 20 threads (grid = headless reference, bar monotonic, aggregate text,
   178 GUI-thread `TH1` refits during the batch all identical), Pass 2 with the intervention dialog opened
   mid-batch, cancel at ~30 % then Pass 2 on 20 partial detectors, single-thread text. All passed.
   **Still to do by hand:** one run in the real app with a display (look and feel of the live grid/status).

## Smaller items noticed along the way

- **Locale and number parsing — checked, no issue in the app.** `QApplication` sets the C locale from the
  environment (Romanian = decimal comma), which makes `atof("3.5") == 3`; `main.cxx` resets
  `LC_NUMERIC` to "C" right after creating the application, nothing changes it back, and iostreams are
  unaffected. Any new program that creates a `QApplication`/`QCoreApplication` (like `rbr_bench`) must do
  the same reset.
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

`rbr_bench` also prints a signal tally per pass (counts of each engine signal, order-sensitive hashes,
progress monotonicity, `batchFinished` totals) — compare those lines too. A reference build must compile
`rbr_bench.cxx` against the reference header (class layout may differ) and link the reference engine's
own moc output (`moc RunByRunEngine.h`) instead of `moc_RunByRunEngine.o`.

Run comparisons for several configurations (`3.5 0`, `3.5 1`, `5 0`, `8 0`, `12 0`). Timings are noisy
(±30 %); compare old/new back to back, each alone on the machine.
