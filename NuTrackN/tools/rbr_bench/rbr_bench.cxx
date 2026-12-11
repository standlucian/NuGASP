// Headless driver: runs RunByRunEngine Pass 1 + Pass 2 with GUI-default settings.
#include "RunByRunEngine.h"
#include "TROOT.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QStringList>
#include <cstdio>
#include <mutex>
#include <cstdlib>
#include <clocale>

// Counts the engine's signals (thread-safe; the hashes are sums, so independent of arrival order) (what the GUI sees) so refactors can be checked against a reference build.
struct SignalTally {
    long started = 0, runs = 0, finished = 0, progress = 0, batches = 0;
    long long runHash = 0, progressHash = 0;
    int lastPct = -1, totalOk = -1, totalFail = -1;
    bool cancelled = false, pctMonotonic = true;
    std::mutex mtx;   // signals arrive directly on the engine's worker threads
    void attach(RunByRunEngine &e) {
        QObject::connect(&e, &RunByRunEngine::detectorStarted, [this](int, int) { std::lock_guard<std::mutex> lk(mtx); ++started; });
        QObject::connect(&e, &RunByRunEngine::runProcessed, [this](int d, int r, int n, const RunCalibResult &res) { std::lock_guard<std::mutex> lk(mtx);
            ++runs; runHash += (long long)(d + 1) * 1000003LL * (r + 1) + n + 7 * (int)res.status;
        });
        QObject::connect(&e, &RunByRunEngine::detectorFinished, [this](int d, int ok, int fail) { std::lock_guard<std::mutex> lk(mtx); ++finished; runHash += 31LL * d + 17LL * ok + fail; });
        QObject::connect(&e, &RunByRunEngine::progressUpdated, [this](int pct, const QString &txt) { std::lock_guard<std::mutex> lk(mtx);
            ++progress; progressHash += pct + qHash(txt) % 1000;
            if (pct < lastPct) pctMonotonic = false;
            lastPct = pct;
        });
        QObject::connect(&e, &RunByRunEngine::batchFinished, [this](bool c, int ok, int fail) { std::lock_guard<std::mutex> lk(mtx); ++batches; cancelled = c; totalOk = ok; totalFail = fail; });
    }
    void print(const char *tag) const {
        std::printf("%s signals: started=%ld runProcessed=%ld finished=%ld progress=%ld (last %d%%, monotonic %d) "
                    "batchFinished=%ld (cancelled=%d ok=%d fail=%d) runHash=%lld progressHash=%lld\n",
                    tag, started, runs, finished, progress, lastPct, (int)pctMonotonic, batches, (int)cancelled,
                    totalOk, totalFail, runHash, progressHash);
    }
};

static void dump(FILE *f, const char *tag, const std::vector<DetectorTrajectory> &tr) {
    for (const auto &t : tr) for (const auto &r : t.runResults) {
        std::fprintf(f, "%s det=%d run=%d st=%d a=%.17g %.17g %.17g sig=%.17g %.17g chi2=%.17g sres=%.17g chunk=%d |",
            tag, r.detectorId, r.runNumber, (int)r.status, r.a0, r.a1, r.a2, r.sigmaA0, r.sigmaA1, r.chi2NDF, r.sRes, r.chunkId);
        for (const auto &a : r.fittedAnchors) std::fprintf(f, " %.17g/%.17g/%.17g/%d", a.centroidCh, a.fwhmCh, a.area, (int)a.isValid);
        std::fprintf(f, " %s\n", r.failureReason.toStdString().c_str());
    }
}
int main(int argc, char **argv) {
    ROOT::EnableThreadSafety();          // as in NuTrackN main.cxx
    QCoreApplication app(argc, argv);
    std::setlocale(LC_NUMERIC, "C");   // as in NuTrackN main.cxx: Qt sets the system locale
    const QString runDir = argv[1], prefix = argv[2], peaks = argv[3];
    RunByRunConfig cfg;
    QDir d(runDir);
    for (const QString &f : d.entryList({prefix + ".*"}, QDir::Files, QDir::Name)) cfg.runFilePaths.push_back(d.filePath(f));
    cfg.detectorStart = 0; cfg.detectorEnd = 24;
    cfg.spectrumChannels = 65536; cfg.spectrumFormat = SpectrumFormat::LongInt32;
    cfg.useQuadratic = argc > 6 && std::atoi(argv[6]) != 0; cfg.maxAllowedDriftCh = 20.0; cfg.maxAllowedChi2NDF = 5.0; cfg.nominalDispersion = 1.0;
    QFile pf(peaks); pf.open(QIODevice::ReadOnly | QIODevice::Text);
    QTextStream in(&pf);
    while (!in.atEnd()) {
        QStringList t = in.readLine().trimmed().split(' ', Qt::SkipEmptyParts);
        if (t.size() < 1) continue;
        AnchorPeakDef a; a.physicalEnergy = t[0].toDouble(); a.energyError = t.size() > 1 ? t[1].toDouble() : 0.05;
        a.initialChannel = a.physicalEnergy; a.searchWindowCh = 5.0; a.minCounts = 20.0; a.expectedFwhmCh = argc > 5 ? QString(argv[5]).toDouble() : 3.5;
        cfg.anchors.push_back(a);
    }
    std::printf("%zu runs x %d detectors, %zu anchors\n", cfg.runFilePaths.size(), cfg.detectorEnd - cfg.detectorStart + 1, cfg.anchors.size());

    RunByRunEngine p1; p1.setConfig(cfg); SignalTally s1; s1.attach(p1);
    // RBR_BENCH_CANCEL_AFTER=N: request a stop after N runProcessed signals in Pass 1 (cancel test)
    const int cancelAfter = qEnvironmentVariableIntValue("RBR_BENCH_CANCEL_AFTER");
    if (cancelAfter > 0) {
        QObject::connect(&p1, &RunByRunEngine::runProcessed, [&p1, &s1, cancelAfter](int, int, int, const RunCalibResult &) {
            if (s1.runs >= cancelAfter) p1.requestStop();
        });
    }
    p1.run(); s1.print("Pass 1");
    if (cancelAfter > 0) {
        FILE *cf = std::fopen(argv[4], "w"); dump(cf, "P1", p1.getTrajectories()); std::fclose(cf);
        std::printf("cancel test: %zu trajectories returned\n", p1.getTrajectories().size());
        if (!qEnvironmentVariableIsSet("RBR_BENCH_PASS2_AFTER_CANCEL")) return 0;
        // As the GUI allows: Pass 2 on the partial Pass 1 result
        RunByRunEngine pc; pc.setConfig(cfg);
        pc.setChunkedMode(true, 5, 0.035 / 100.0, true, 25.0, p1.getTrajectories());
        pc.run();
        std::printf("Pass 2 after cancelled Pass 1: completed, %zu trajectories\n", pc.getTrajectories().size());
        return 0;
    }
    int ok = 0, n = 0; for (auto &t : p1.getTrajectories()) { ok += t.successCount; n += t.runResults.size(); }
    FILE *df = std::fopen(argv[4], "w");
    dump(df, "P1", p1.getTrajectories());
    std::printf("Pass 1: %d / %d successful\n", ok, n);

    RunByRunEngine p2; p2.setConfig(cfg);
    p2.setChunkedMode(true, 5, 0.035 / 100.0, true, 25.0, p1.getTrajectories());
    SignalTally s2; s2.attach(p2);
    p2.run();
    s2.print("Pass 2");
    ok = 0; n = 0; for (auto &t : p2.getTrajectories()) { ok += t.successCount; n += t.runResults.size(); }
    dump(df, "P2", p2.getTrajectories()); std::fclose(df);
    std::printf("Pass 2: %d / %d successful\n", ok, n);
}
