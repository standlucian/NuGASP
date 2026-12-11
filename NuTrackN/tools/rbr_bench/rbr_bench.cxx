// Headless driver: runs RunByRunEngine Pass 1 + Pass 2 with GUI-default settings.
#include "RunByRunEngine.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QStringList>
#include <cstdio>
#include <cstdlib>
static void dump(FILE *f, const char *tag, const std::vector<DetectorTrajectory> &tr) {
    for (const auto &t : tr) for (const auto &r : t.runResults) {
        std::fprintf(f, "%s det=%d run=%d st=%d a=%.17g %.17g %.17g sig=%.17g %.17g chi2=%.17g sres=%.17g chunk=%d |",
            tag, r.detectorId, r.runNumber, (int)r.status, r.a0, r.a1, r.a2, r.sigmaA0, r.sigmaA1, r.chi2NDF, r.sRes, r.chunkId);
        for (const auto &a : r.fittedAnchors) std::fprintf(f, " %.17g/%.17g/%.17g/%d", a.centroidCh, a.fwhmCh, a.area, (int)a.isValid);
        std::fprintf(f, " %s\n", r.failureReason.toStdString().c_str());
    }
}
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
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

    RunByRunEngine p1; p1.setConfig(cfg); p1.run();
    int ok = 0, n = 0; for (auto &t : p1.getTrajectories()) { ok += t.successCount; n += t.runResults.size(); }
    FILE *df = std::fopen(argv[4], "w");
    dump(df, "P1", p1.getTrajectories());
    std::printf("Pass 1: %d / %d successful\n", ok, n);

    RunByRunEngine p2; p2.setConfig(cfg);
    p2.setChunkedMode(true, 5, 0.035 / 100.0, true, 25.0, p1.getTrajectories());
    p2.run();
    ok = 0; n = 0; for (auto &t : p2.getTrajectories()) { ok += t.successCount; n += t.runResults.size(); }
    dump(df, "P2", p2.getTrajectories()); std::fclose(df);
    std::printf("Pass 2: %d / %d successful\n", ok, n);
}
