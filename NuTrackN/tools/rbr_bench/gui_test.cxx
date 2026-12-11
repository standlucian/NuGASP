// Headless scenario test of the real RunByRunManager dialog: drives Pass 1 / Pass 2 / cancel / intervention
// through its slots on a real QMainCanvas and checks grid, status text and progress bar. Test-only: it reaches
// private members with #define private public. Usage: QT_QPA_PLATFORM=offscreen gui_test <runDir> <peaks.dat>
// (expects the G0.* series at 1.0 keV/ch, detectors 0-24, 64k channels).
#include <QApplication>
#include <QTimer>
#include <QEventLoop>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QLabel>
#include <QProgressBar>
#include <QTableWidget>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QPushButton>
#include <QMessageBox>
#include <QFileInfo>
#include <QThread>
#include <clocale>
#include <cstdio>
#include <set>
#include <vector>
#include <string>
#include <map>
#include <memory>
#include <atomic>
#include <functional>
#include "TROOT.h"
#include "TApplication.h"
#include "RunByRunEngine.h"
#include "SpectrumImportDialog.h"
#include "canvas.h"
#define private public
#define protected public
#include "RunByRunManager.h"
#undef private
#undef protected

static int g_fail = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++g_fail; std::printf("  FAIL: " __VA_ARGS__); std::printf("\n"); } else { std::printf("  ok:   " __VA_ARGS__); std::printf("\n"); } } while (0)

struct Watch {
    std::vector<int> progress; std::vector<std::string> texts; std::vector<std::string> modals;
    int lastPct = -1; bool backwards = false;
};

static void waitUntilIdle(RunByRunManager &m, Watch &w, std::function<void()> tick = {}) {
    QEventLoop loop; QTimer t; t.setInterval(5);
    QObject::connect(&t, &QTimer::timeout, [&]() {
        const std::string s = m.m_lblStatusText->text().toStdString();
        if (w.texts.empty() || w.texts.back() != s) w.texts.push_back(s);
        if (tick) tick();
        if (!m.m_isRunning) loop.quit();
    });
    t.start(); loop.exec();
    QCoreApplication::processEvents();
    const std::string s = m.m_lblStatusText->text().toStdString();
    if (w.texts.empty() || w.texts.back() != s) w.texts.push_back(s);
}

static std::map<std::string,int> gridCounts(RunByRunManager &m) {
    std::map<std::string,int> c;
    for (int r = 0; r < m.m_gridMatrix->rowCount(); ++r)
        for (int col = 0; col < m.m_gridMatrix->columnCount(); ++col) {
            auto *it = m.m_gridMatrix->item(r, col);
            std::string k = it ? it->text().toStdString() : "(null)";
            if (k.rfind("~", 0) == 0) k = "~fallback";
            c[k]++;
        }
    return c;
}

static void printTexts(const Watch &w, size_t maxShow = 6) {
    std::set<std::string> uniq(w.texts.begin(), w.texts.end());
    std::printf("  status texts seen: %zu distinct; first/last few:\n", uniq.size());
    for (size_t i = 0; i < w.texts.size() && i < 3; ++i) std::printf("    | %s\n", w.texts[i].c_str());
    if (w.texts.size() > 3) std::printf("    | ...\n");
    for (size_t i = w.texts.size() > maxShow - 3 ? w.texts.size() - (maxShow - 3) : 3; i < w.texts.size(); ++i)
        std::printf("    | %s\n", w.texts[i].c_str());
}

int main(int argc, char **argv) {
    const QString runDir = QString::fromLocal8Bit(argv[1]), peaks = QString::fromLocal8Bit(argv[2]);
    ROOT::EnableThreadSafety();
    int rargc = 1;
    TApplication rootapp("t", &rargc, argv);
    QApplication app(argc, argv);
    std::setlocale(LC_NUMERIC, "C");
    qRegisterMetaType<RunCalibResult>("RunCalibResult");

    QMainCanvas canvas(nullptr);           // real main window, as in main.cxx
    canvas.setGeometry(80, 80, 1200, 800);
    canvas.show();
    QCoreApplication::processEvents();
    RunByRunManager m(qEnvironmentVariableIsSet("GUI_TEST_NO_CANVAS") ? nullptr : &canvas);

    // Modal closer (issue report / intervention dialogs)
    Watch *cur = nullptr;
    QTimer closer; closer.setInterval(30);
    QObject::connect(&closer, &QTimer::timeout, [&]() {
        if (QWidget *w = QApplication::activeModalWidget()) {
            if (cur) cur->modals.push_back(w->windowTitle().toStdString());
            w->close();
        }
    });
    closer.start();

    // Configure like a user would
    QDir d(runDir);
    m.m_runFilePaths.clear();
    for (const QString &f : d.entryList({"G0.*"}, QDir::Files, QDir::Name)) m.m_runFilePaths.push_back(d.filePath(f));
    m.m_spinDispersion->setValue(1.0);
    m.m_spinDetStart->setValue(0); m.m_spinDetEnd->setValue(24);
    m.m_comboChannelLength->setCurrentIndex(m.m_comboChannelLength->findData(65536));
    m.m_anchors.clear();
    QFile pf(peaks); pf.open(QIODevice::ReadOnly | QIODevice::Text); QTextStream in(&pf);
    while (!in.atEnd()) {
        QStringList t = in.readLine().trimmed().split(' ', Qt::SkipEmptyParts);
        if (t.isEmpty()) continue;
        AnchorPeakDef a; a.physicalEnergy = t[0].toDouble(); a.energyError = t.size() > 1 ? t[1].toDouble() : 0.05;
        a.initialChannel = a.physicalEnergy; a.searchWindowCh = 5.0; a.minCounts = 20.0; a.expectedFwhmCh = 3.5;
        m.m_anchors.push_back(a);
    }
    m.populateAnchorTable();
    std::printf("%zu runs, detectors %d-%d, %zu anchors, ideal threads %d\n", m.m_runFilePaths.size(),
                m.m_spinDetStart->value(), m.m_spinDetEnd->value(), m.m_anchors.size(), QThread::idealThreadCount());

    // Reference GUI-thread TH1 fit (the interactive refit path) for the concurrency check
    std::vector<double> spec; ReadSpectrumData(m.m_runFilePaths[0].toStdString(), SpectrumFormat::LongInt32, 65536, 3, spec);
    const FittedAnchor refFit = RunByRunEngine::fitAnchorPeak(spec, 511.0, 8.0, 20.0, 511.0);

    // ---------- Scenario A: full Pass 1, parallel, with GUI-thread TH1 fits during the batch ----------
    std::printf("\n[A] Pass 1, full batch, %s threads\n", qEnvironmentVariableIsSet("NUTRACKN_RBR_THREADS") ? "forced" : "default");
    Watch wA; cur = &wA;
    QObject::connect(m.m_progressBar, &QProgressBar::valueChanged, [&](int v) {
        if (!cur) return; cur->progress.push_back(v);
        if (v < cur->lastPct && v != 0) cur->backwards = true;
        cur->lastPct = v;
    });
    int guiFits = 0, guiFitMismatch = 0;
    QMetaObject::invokeMethod(&m, "onStartCalibrationClicked");
    waitUntilIdle(m, wA, [&]() {
        FittedAnchor f = RunByRunEngine::fitAnchorPeak(spec, 511.0, 8.0, 20.0, 511.0);
        ++guiFits; if (f.centroidCh != refFit.centroidCh || f.area != refFit.area) ++guiFitMismatch;
    });
    auto cA = gridCounts(m);
    std::printf("  grid: "); for (auto &kv : cA) std::printf("%s=%d ", kv.first.c_str(), kv.second); std::printf("\n");
    printTexts(wA);
    CHECK(m.m_engine && m.m_engine->activeThreadCount() > 1, "engine used %d threads", m.m_engine ? m.m_engine->activeThreadCount() : -1);
    CHECK(cA["Pending"] == 0, "no cell left Pending");
    CHECK(cA["GOOD"] == 1417, "GOOD cells = %d (headless reference 1417)", cA["GOOD"]);
    CHECK(!wA.backwards, "progress bar never moved backwards (%zu updates)", wA.progress.size());
    CHECK(m.m_progressBar->value() == 100, "progress ends at 100");
    CHECK(wA.texts.back().find("Batch completed") != std::string::npos, "final status is the batch summary");
    bool sawAgg = false; for (auto &t : wA.texts) if (t.find("detectors on") != std::string::npos) sawAgg = true;
    CHECK(sawAgg, "aggregate parallel status text shown");
    bool sawSingle = false; for (auto &t : wA.texts) if (t.find("Aligning Detector #") != std::string::npos) sawSingle = true;
    CHECK(!sawSingle, "no per-detector text while parallel");
    CHECK(guiFits > 10 && guiFitMismatch == 0, "%d GUI-thread TH1 fits during batch, %d differed from reference", guiFits, guiFitMismatch);
    CHECK(m.m_completedTrajectories.size() == 25, "25 trajectories stored");
    CHECK(m.m_btnChunkCalib->isEnabled() && m.m_btnStart->isEnabled(), "buttons re-enabled");
    std::printf("  modal dialogs closed: %zu\n", wA.modals.size());

    // ---------- Scenario B: Pass 2 with an intervention dialog opened mid-batch ----------
    std::printf("\n[B] Pass 2 (chunked), intervention dialog opened while running\n");
    Watch wB; cur = &wB; bool openedDlg = false;
    QMetaObject::invokeMethod(&m, "onChunkCalibClicked");
    waitUntilIdle(m, wB, [&]() {
        if (!openedDlg && m.m_progressBar->value() >= 20) {
            openedDlg = true;
            // find a FAIL/INTERVENE cell from Pass 1 to open
            for (int r = 0; r < m.m_gridMatrix->rowCount() && openedDlg; ++r)
                for (int c = 0; c < m.m_gridMatrix->columnCount(); ++c) {
                    auto *it = m.m_gridMatrix->item(r, c);
                    if (it && (it->text() == "INTERVENE" || it->text() == "FAIL")) { m.onCellDoubleClicked(r, c); r = 1 << 20; break; }
                }
        }
    });
    auto cB = gridCounts(m);
    std::printf("  grid: "); for (auto &kv : cB) std::printf("%s=%d ", kv.first.c_str(), kv.second); std::printf("\n");
    printTexts(wB);
    CHECK(cB["Pending"] == 0, "no cell left Pending");
    CHECK(!wB.backwards, "progress bar never moved backwards (%zu updates)", wB.progress.size());
    CHECK(wB.texts.back().find("Batch completed") != std::string::npos, "final status is the batch summary");
    std::printf("  dialog opened mid-batch: %s; modal dialogs closed: %zu", openedDlg ? "yes" : "no", wB.modals.size());
    for (auto &t : wB.modals) std::printf(" [%s]", t.c_str()); std::printf("\n");

    // ---------- Scenario C: cancel Pass 1 at ~30%, then Pass 2 on the partial result ----------
    std::printf("\n[C] Pass 1 cancelled at ~30%%, then Pass 2 on the partial result\n");
    Watch wC; cur = &wC; bool cancelled = false; size_t textsAtCancel = 0;
    QMetaObject::invokeMethod(&m, "onStartCalibrationClicked");
    waitUntilIdle(m, wC, [&]() {
        if (!cancelled && m.m_progressBar->value() >= 30) {
            cancelled = true; QMetaObject::invokeMethod(&m, "onCancelCalibrationClicked");
            QCoreApplication::processEvents(); textsAtCancel = wC.texts.size();
        }
    });
    printTexts(wC);
    bool onlyCancelTexts = true;
    for (size_t i = textsAtCancel; i < wC.texts.size(); ++i) {
        const auto &t = wC.texts[i];
        if (t.find("Cancelling") == std::string::npos && t.find("cancelled") == std::string::npos) { onlyCancelTexts = false; std::printf("    unexpected after cancel: %s\n", t.c_str()); }
    }
    CHECK(cancelled, "cancel requested");
    CHECK(onlyCancelTexts, "after Cancel only 'Cancelling...' / 'cancelled' texts shown");
    CHECK(wC.texts.back().find("cancelled") != std::string::npos, "final status says cancelled");
    size_t partial = 0, complete = 0;
    for (auto &t : m.m_completedTrajectories) (t.runResults.size() == m.m_runFilePaths.size() ? complete : partial)++;
    std::printf("  trajectories after cancel: %zu (%zu complete, %zu partial)\n", m.m_completedTrajectories.size(), complete, partial);
    CHECK(m.m_btnChunkCalib->isEnabled(), "chunk button enabled after cancel");
    Watch wC2; cur = &wC2;
    QMetaObject::invokeMethod(&m, "onChunkCalibClicked");
    waitUntilIdle(m, wC2);
    printTexts(wC2, 4);
    CHECK(wC2.texts.back().find("Batch completed") != std::string::npos, "Pass 2 after cancelled Pass 1 completes");
    CHECK(!wC2.backwards, "progress never backwards");

    // ---------- Scenario D: single thread keeps the per-detector text ----------
    std::printf("\n[D] Pass 1 with NUTRACKN_RBR_THREADS=1 (cancelled at 5%%)\n");
    qputenv("NUTRACKN_RBR_THREADS", "1");
    Watch wD; cur = &wD; bool cD = false;
    QMetaObject::invokeMethod(&m, "onStartCalibrationClicked");
    waitUntilIdle(m, wD, [&]() { if (!cD && m.m_progressBar->value() >= 5) { cD = true; QMetaObject::invokeMethod(&m, "onCancelCalibrationClicked"); } });
    printTexts(wD, 5);
    bool sawDet = false; for (auto &t : wD.texts) if (t.find("Aligning Detector #") != std::string::npos || t.find("Processing Detector #") != std::string::npos) sawDet = true;
    CHECK(m.m_engine->activeThreadCount() == 1, "1 thread used");
    CHECK(sawDet, "per-detector text shown with one thread");

    std::printf("\n%s: %d failed checks\n", g_fail ? "FAILED" : "ALL PASSED", g_fail);
    return g_fail != 0;
}
