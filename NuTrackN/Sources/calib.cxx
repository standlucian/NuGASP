#include "calib.h"
#include "RunByRunEngine.h"
#include "Design.h"
#include "canvas.h"
#include "tracknhistogram.h"

#include <iostream>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <vector>
#include <algorithm>
#include <cmath>
#include <functional>

#include <QDialog>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QString>
#include <QScrollArea>
#include <QTabWidget>
#include <QComboBox>
#include <QTableWidget>
#include <QHeaderView>
#include <QFileDialog>
#include <QMessageBox>
#include <QGroupBox>
#include <QFile>
#include <QDir>
#include <QTimer>
#include <QDoubleValidator>
#include <QSignalBlocker>
#include <QLocale>
#include <QFileInfo>
#include "NuFileDialog.h"
#include "RemoteClient.h"

//==============================================================================
// Persistent energy memory retained across calibration dialog sessions
//==============================================================================
// Remembered (channel, energy) pairs from previous Cal2P / DK reference fits. Energies are
// recalled by channel proximity (not by row position), so a remembered energy is only offered
// for a point that sits at (nearly) the same channel as when it was entered.
struct RememberedCalPoint { double channel; double energy; };
static std::vector<RememberedCalPoint> s_rememberedPoints;
static int s_lastUsedPoints = 2; // Defaults to 2 on first use after program start

// Channel tolerance for matching a remembered energy: 3 ch or 0.5% of the channel, whichever is larger.
static double rememberedChannelTolerance(double ch)
{
    return std::max(3.0, 0.005 * std::abs(ch));
}

// Returns the remembered energy whose channel lies closest to ch (within tolerance), or 0 if none.
static double lookupRememberedEnergy(double ch)
{
    const double tol = rememberedChannelTolerance(ch);
    double bestDist = tol;
    double bestEnergy = 0.0;
    for (const RememberedCalPoint &p : s_rememberedPoints) {
        const double d = std::abs(p.channel - ch);
        if (d <= bestDist) {
            bestDist = d;
            bestEnergy = p.energy;
        }
    }
    return bestEnergy;
}

// Stores (channel, energy) pairs, replacing any older entry near the same channel.
static void rememberCalibrationPoints(const std::vector<double> &chs, const std::vector<double> &ens)
{
    const std::size_t n = std::min(chs.size(), ens.size());
    for (std::size_t i = 0; i < n; ++i) {
        const double tol = rememberedChannelTolerance(chs[i]);
        s_rememberedPoints.erase(
            std::remove_if(s_rememberedPoints.begin(), s_rememberedPoints.end(),
                           [&](const RememberedCalPoint &p) { return std::abs(p.channel - chs[i]) <= tol; }),
            s_rememberedPoints.end());
        s_rememberedPoints.push_back({chs[i], ens[i]});
    }
    constexpr std::size_t kMaxRemembered = 64;
    if (s_rememberedPoints.size() > kMaxRemembered) {
        s_rememberedPoints.erase(s_rememberedPoints.begin(),
                                 s_rememberedPoints.end() - kMaxRemembered);
    }
}

// Formats an energy without truncating literature precision (e.g. 1173.228, not 1173.23).
static QString formatCalEnergy(double en)
{
    return QString::number(en, 'g', 10);
}
static QString s_lastCalibrationFilePath;
static std::vector<CalibDetector> s_cachedDetectors;

// A detector listed more than once (e.g. after an Append save) keeps only its last
// entry, at the position of its first one. Returns how many entries were superseded.
static int dropSupersededEntries(std::vector<CalibDetector> &dets)
{
    std::vector<CalibDetector> out;
    for (const auto &d : dets) {
        auto it = std::find_if(out.begin(), out.end(), [&](const CalibDetector &o) {
            return o.group == d.group && o.run == d.run && o.detectorId == d.detectorId;
        });
        if (it != out.end()) *it = d;
        else out.push_back(d);
    }
    const int dropped = static_cast<int>(dets.size() - out.size());
    dets.swap(out);
    return dropped;
}

static QString supersededNote(int dropped)
{
    return dropped > 0 ? QString("; %1 earlier duplicate entr%2 superseded by later ones")
                             .arg(dropped).arg(dropped == 1 ? "y" : "ies")
                       : QString();
}

// Run number of a GASP spectrum file: the all-digit extension (G0.0123 -> 123). -1 if none.
int RunNumberFromSpectrumPath(const std::string &path)
{
    const QString suffix = QFileInfo(QString::fromStdString(path)).suffix();
    if (suffix.isEmpty()) return -1;
    for (QChar c : suffix) if (!c.isDigit()) return -1;
    bool ok = false;
    const int run = suffix.toInt(&ok);
    return ok ? run : -1;
}

// Calibration entry for a spectrum identified by detector (spectrum index) and run:
// the entry for that detector and run, else a run-independent entry (run 0) for that detector.
static const CalibDetector *findCalibrationEntry(const std::vector<CalibDetector> &dets, int detector, int run)
{
    if (run >= 0) {
        for (const auto &d : dets) if (d.detectorId == detector && d.run == run) return &d;
    }
    for (const auto &d : dets) if (d.detectorId == detector && d.run == 0) return &d;
    return nullptr;
}

//==============================================================================
// ParseCalibrationFile
//==============================================================================
// A detector listed more than once keeps its last entry (see dropSupersededEntries).
// Parses energy calibration files in:
//   1. GASP multi-detector .mcal format (group, detId, nSeg, [order, c0..c_ord-1, chMax]...)
//   2. Multi-detector table format (detId, a0, a1, [a2], [a3]...)
//   3. Single detector polynomial format (a0, a1, [a2], [a3]...)
//==============================================================================
bool ParseCalibrationFile(const QString &filePath,
                          std::vector<CalibDetector> &outDetectors,
                          QString &outFormatInfo)
{
    outDetectors.clear();
    std::ifstream file(filePath.toStdString());
    if (!file.is_open()) {
        outFormatInfo = "Cannot open file.";
        return false;
    }

    std::vector<std::string> lines;
    std::string line;
    while (std::getline(file, line)) {
        size_t start = line.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) continue;
        size_t end = line.find_last_not_of(" \t\r\n");
        std::string trimmed = line.substr(start, end - start + 1);
        if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == '!' ||
            (trimmed.size() >= 2 && trimmed.substr(0, 2) == "//")) {
            continue;
        }
        lines.push_back(trimmed);
    }

    if (lines.empty()) {
        outFormatInfo = "File contains no valid calibration data.";
        return false;
    }

    // Format 0: legacy Xtrackn / gsort .cal records "run det ncoef a0 .. a(ncoef-1)"
    // (CT's CALnnn.DAT, gsort RECAL). Each line must hold exactly 3 + ncoef numbers,
    // which no .mcal line does.
    {
        std::vector<CalibDetector> recs;
        bool isXtrackn = true;
        auto isInt = [](double v) { return std::abs(v - std::round(v)) < 1e-9; };
        for (const auto &ln : lines) {
            std::istringstream iss(ln);
            std::vector<double> t;
            double v;
            while (iss >> v) t.push_back(v);
            if (!iss.eof() || t.size() < 4 || !isInt(t[0]) || !isInt(t[1]) || !isInt(t[2]) ||
                t[0] < 0 || t[1] < 0 || t[2] < 1 || t[2] > 10 ||
                t.size() != 3 + static_cast<size_t>(t[2])) {
                isXtrackn = false;
                break;
            }
            CalibDetector det;
            det.group = 1;
            det.run = static_cast<int>(t[0]);
            det.detectorId = static_cast<int>(t[1]);
            det.numSegments = 1;
            CalibSegment seg;
            seg.maxChannel = 1e9;
            seg.coeffs.assign(t.begin() + 3, t.end());
            det.segments.push_back(seg);
            recs.push_back(det);
        }
        if (isXtrackn && !recs.empty()) {
            const int dropped = dropSupersededEntries(recs);
            outDetectors = recs;
            outFormatInfo = QString("Xtrackn calibration records (%1 entr%2%3)")
                                .arg(recs.size()).arg(recs.size() == 1 ? "y" : "ies").arg(supersededNote(dropped));
            return true;
        }
    }

    // Format 1: GASP multi-detector piecewise polynomial format
    bool isGaspMcal = true;
    std::vector<CalibDetector> mcalDets;
    for (const auto &ln : lines) {
        std::istringstream iss(ln);
        CalibDetector det;
        if (!(iss >> det.group >> det.detectorId >> det.numSegments)) {
            isGaspMcal = false;
            break;
        }
        if (det.numSegments <= 0 || det.numSegments > 20) {
            isGaspMcal = false;
            break;
        }
        for (int s = 0; s < det.numSegments; ++s) {
            int order = 0;
            if (!(iss >> order) || order <= 0 || order > 10) {
                isGaspMcal = false;
                break;
            }
            CalibSegment seg;
            for (int k = 0; k < order; ++k) {
                double c = 0.0;
                if (!(iss >> c)) {
                    isGaspMcal = false;
                    break;
                }
                seg.coeffs.push_back(c);
            }
            if (!isGaspMcal) break;
            if (!(iss >> seg.maxChannel)) {
                isGaspMcal = false;
                break;
            }
            det.segments.push_back(seg);
        }
        if (!isGaspMcal || det.segments.size() != static_cast<size_t>(det.numSegments)) {
            isGaspMcal = false;
            break;
        }
        mcalDets.push_back(det);
    }

    if (isGaspMcal && !mcalDets.empty()) {
        const int dropped = dropSupersededEntries(mcalDets);
        outDetectors = mcalDets;
        outFormatInfo = QString("GASP Multi-detector format (%1 detectors, piecewise%2)")
                            .arg(mcalDets.size()).arg(supersededNote(dropped));
        return true;
    }

    outFormatInfo = "Unrecognized calibration file format (expected Xtrackn .cal records or GASP .mcal).";
    return false;
}

//==============================================================================
// SaveCalibrationFile
//==============================================================================
// Writes the calibration lines. withHeader adds the comment header of a new .mcal file.
// .cal files are always legacy Xtrackn / gsort records, one per detector whatever their
// number, and never carry comment lines: gsort's RECAL stops reading at the first line
// it cannot parse. Record: run det ncoef a0 a1 [a2 a3] (list-directed, as gsort reads it).
static void writeCalibrationLines(std::ostream &out,
                                  const std::vector<CalibDetector> &detectors,
                                  bool isMcalFormat, bool withHeader)
{
    if (isMcalFormat) {
        if (withHeader) {
            out << "! GASPware Multi-detector Calibration File\n";
            out << "! Format: group detId numSegments [order a0 a1 a2 a3 chMax]...\n";
        }
        for (const auto &det : detectors) {
            out << det.group << " " << det.detectorId << " " << det.segments.size();
            for (const auto &seg : det.segments) {
                out << " " << seg.coeffs.size();
                for (double c : seg.coeffs) {
                    out << " " << std::scientific << std::setprecision(6) << c;
                }
                out << " " << std::fixed << std::setprecision(0) << seg.maxChannel;
            }
            out << "\n";
        }
    } else {
        for (const auto &det : detectors) {
            if (det.segments.empty()) continue;
            const auto &coeffs = det.segments.front().coeffs;   // single segment (checked by callers)
            char head[32];
            std::snprintf(head, sizeof(head), "%5d%5d%3d", det.run, det.detectorId, static_cast<int>(coeffs.size()));
            out << head;
            for (double c : coeffs) {
                char num[32];
                std::snprintf(num, sizeof(num), " %15.8e", c);
                out << num;
            }
            out << "\n";
        }
    }
}

// .cal records hold one polynomial per detector; piecewise calibrations need .mcal.
static bool hasPiecewise(const std::vector<CalibDetector> &detectors)
{
    for (const auto &d : detectors) {
        if (d.segments.size() > 1) return true;
    }
    return false;
}

bool SaveCalibrationFile(const QString &filePath,
                         const std::vector<CalibDetector> &detectors,
                         bool isMcalFormat)
{
    if (!isMcalFormat && hasPiecewise(detectors)) return false;
    QDir().mkpath(QFileInfo(filePath).absolutePath());
    std::ofstream out(filePath.toStdString());
    if (!out.is_open()) return false;
    writeCalibrationLines(out, detectors, isMcalFormat, true);
    return static_cast<bool>(out);
}

//==============================================================================
// SaveCalibrationWithPrompt
//==============================================================================
// If the destination exists, asks whether to Overwrite it, Merge into it (replace
// the saved detectors' entries by detector ID, keep the others, add new ones) or
// Append to it (add lines at the end; on loading, the last entry of a detector wins).
// Merge and Append keep the existing file's format (.mcal lines or ID table) and
// refuse files they cannot read. Remote files are downloaded first and uploaded after.
//==============================================================================
bool SaveCalibrationWithPrompt(QWidget *parent,
                               const QString &localPath,
                               const QString &remotePath,
                               bool isRemote,
                               const std::vector<CalibDetector> &detectors,
                               QString *outSummary)
{
    const QString shownPath = (isRemote && !remotePath.isEmpty()) ? remotePath : localPath;
    const QString fileName = QFileInfo(shownPath).fileName();
    const QString title = "Save Calibration";
    auto fail = [&](const QString &msg) {
        QMessageBox::critical(parent, title, msg);
        return false;
    };
    if (detectors.empty()) return fail("No calibration to save.");

    QStringList ids;
    for (const auto &d : detectors) {
        ids << (d.run > 0 ? QString("%1 (run %2)").arg(d.detectorId).arg(d.run) : QString::number(d.detectorId));
    }
    const QString idText = (detectors.size() == 1 ? "detector " : "detectors ") + ids.join(", ");

    // 1. Does the destination exist?
    std::shared_ptr<RemoteSession> session;
    bool exists = false;
    if (isRemote && !remotePath.isEmpty()) {
        session = RemoteSession::globalSession();
        exists = session && session->isConnected() && session->fileExists(remotePath);
    } else {
        exists = QFileInfo::exists(localPath);
    }

    enum class Mode { Overwrite, Merge, Append } mode = Mode::Overwrite;
    if (exists) {
        QMessageBox box(QMessageBox::Question, title,
                        QString("The file '%1' already exists.").arg(fileName),
                        QMessageBox::NoButton, parent);
        box.setInformativeText(QString(
            "Overwrite: replace the whole file with this calibration.\n\n"
            "Merge: replace only the entries of %1 (by detector ID), keep all other detectors, "
            "and add %1 if missing. The file is rewritten, so comment lines are not kept.\n\n"
            "Append: add this calibration at the end and leave the existing lines untouched. "
            "When a detector is listed more than once, NuTrackN uses its last entry.").arg(idText));
        QPushButton *btnOverwrite = box.addButton("Overwrite", QMessageBox::DestructiveRole);
        QPushButton *btnMerge = box.addButton("Merge", QMessageBox::AcceptRole);
        QPushButton *btnAppend = box.addButton("Append", QMessageBox::AcceptRole);
        box.addButton(QMessageBox::Cancel);
        box.setDefaultButton(btnMerge);
        box.exec();
        if (box.clickedButton() == btnOverwrite) mode = Mode::Overwrite;
        else if (box.clickedButton() == btnMerge) mode = Mode::Merge;
        else if (box.clickedButton() == btnAppend) mode = Mode::Append;
        else return false;
    }

    bool isMcal = shownPath.endsWith(".mcal", Qt::CaseInsensitive);
    const QString piecewiseMsg = "A piecewise (multi-segment) calibration cannot be written as .cal records, "
                                 "which hold one polynomial per detector. Save it as .mcal.";
    QString summary;

    if (mode == Mode::Overwrite) {
        if (!isMcal && hasPiecewise(detectors)) return fail(piecewiseMsg);
        if (!SaveCalibrationFile(localPath, detectors, isMcal)) {
            return fail(QString("Failed to write '%1'.").arg(localPath));
        }
        summary = exists ? QString("overwrote the file with %1").arg(idText)
                         : QString("saved %1").arg(idText);
    } else {
        // 2. Read the existing file (remote: refresh the local cache copy first).
        if (session) {
            QString err;
            if (!session->downloadFile(remotePath, localPath, nullptr, &err, nullptr, true, true)) {
                return fail(QString("Could not download the existing remote file:\n%1").arg(err));
            }
        }
        std::vector<CalibDetector> existing;
        QString info;
        const bool readable = ParseCalibrationFile(localPath, existing, info);
        const bool empty = !readable && info.startsWith("File contains no valid");
        if (!readable && !empty) {
            return fail(QString("'%1' could not be read as a calibration file (%2).\n"
                                "Choose Overwrite to replace it, or save to another file.").arg(fileName, info));
        }
        // Keep a .mcal file as .mcal; otherwise it holds Xtrackn .cal records.
        const bool existingIsMcal = readable && info.startsWith("GASP Multi");
        if (readable) isMcal = existingIsMcal;
        if (!isMcal && hasPiecewise(detectors)) return fail(piecewiseMsg);
        if (!isMcal && hasPiecewise(existing)) {
            return fail(QString("'%1' holds piecewise calibrations, which .cal records cannot hold. "
                                "Save to a .mcal file instead.").arg(fileName));
        }

        if (mode == Mode::Merge || empty) {
            int replaced = 0;
            std::vector<CalibDetector> merged = existing;
            for (const auto &d : detectors) {
                auto it = std::find_if(merged.begin(), merged.end(), [&](const CalibDetector &o) {
                    return o.detectorId == d.detectorId && o.run == d.run &&
                           (!existingIsMcal || o.group == d.group);
                });
                if (it != merged.end()) { *it = d; ++replaced; }
                else merged.push_back(d);
            }
            if (!SaveCalibrationFile(localPath, merged, isMcal)) {
                return fail(QString("Failed to write '%1'.").arg(localPath));
            }
            summary = QString("merged %1 (%2 replaced, %3 added); the file now holds %4 entr%5")
                          .arg(idText).arg(replaced).arg(static_cast<int>(detectors.size()) - replaced)
                          .arg(merged.size()).arg(merged.size() == 1 ? "y" : "ies");
        } else {
            std::ofstream out(localPath.toStdString(), std::ios::app);
            if (!out.is_open()) return fail(QString("Failed to open '%1' for appending.").arg(localPath));
            writeCalibrationLines(out, detectors, isMcal, false);
            if (!out) return fail(QString("Failed to append to '%1'.").arg(localPath));
            summary = QString("appended %1 to the existing %2 entr%3")
                          .arg(idText).arg(existing.size()).arg(existing.size() == 1 ? "y" : "ies");
        }
    }

    // 3. Remote: upload the result.
    if (isRemote && !remotePath.isEmpty()) {
        if (!NuFileDialog::finishRemoteSave(localPath, remotePath, nullptr, parent)) return false;
    }
    if (outSummary) *outSummary = summary;
    return true;
}

//==============================================================================
// SaveXtracknCalFile
//==============================================================================
// Strict legacy Xtrackn format:
//   WRITE(lun, '(I5,I5,I3,F10.3,F10.6,<NlORD>G14.6)') IlTAP, IlADC, NlCO, a0, a1, [a2]
//==============================================================================
bool SaveXtracknCalFile(const QString &filePath,
                        const std::vector<RunCalibResult> &results,
                        QString *errorMsg)
{
    QDir().mkpath(QFileInfo(filePath).absolutePath());
    std::ofstream out(filePath.toStdString());
    if (!out.is_open()) {
        if (errorMsg) *errorMsg = QString("Could not open file for writing: %1").arg(filePath);
        return false;
    }

    const char *oldLocale = std::setlocale(LC_NUMERIC, nullptr);
    std::string prevLoc = oldLocale ? oldLocale : "C";
    std::setlocale(LC_NUMERIC, "C");

    for (const auto &res : results) {
        // Skip failed or dead detectors completely: GASPware gsort (gsortcom1.F L1632-L1634)
        // eliminates missing ADCs (det(jx).id = -1) when omitted from the .cal file.
        if (res.status != RunCalibStatus::Success || res.a1 <= 0.0) {
            continue;
        }

        // Write a0 directly without extra offset so sorted peaks in gsort map exactly
        // to true literature physical energies:
        const double gsortA0 = res.a0;

        char line[256];
        if (res.numCoeffs >= 3 && std::abs(res.a2) > 1e-15) {
            std::snprintf(line, sizeof(line), "%5d%5d%3d%10.3f%10.6f%14.6e\n",
                          res.runNumber, res.detectorId, 3, gsortA0, res.a1, res.a2);
        } else {
            std::snprintf(line, sizeof(line), "%5d%5d%3d%10.3f%10.6f\n",
                          res.runNumber, res.detectorId, 2, gsortA0, res.a1);
        }
        for (char *p = line; *p; ++p) {
            if (*p == ',') *p = '.';
        }
        out << line;
    }

    std::setlocale(LC_NUMERIC, prevLoc.c_str());
    return true;
}

//==============================================================================
// SaveXtracknPerRunCalFiles
//==============================================================================
bool SaveXtracknPerRunCalFiles(const QString &outputDir,
                               const std::vector<RunCalibResult> &results,
                               QString *errorMsg)
{
    QDir dir(outputDir);
    if (!dir.exists()) {
        dir.mkpath(".");
    }

    std::map<QString, std::vector<RunCalibResult>> byRun;
    for (const auto &r : results) {
        QString base = r.runFileName;
        if (base.isEmpty()) {
            base = QString("run_%1").arg(r.runNumber, 4, 10, QChar('0'));
        }
        byRun[base].push_back(r);
    }

    for (const auto &pair : byRun) {
        QString runBase = pair.first;
        QString filePath = dir.filePath(runBase + ".cal");
        if (!SaveXtracknCalFile(filePath, pair.second, errorMsg)) {
            return false;
        }
    }
    return true;
}

//==============================================================================
// SaveNuTrackNUcalFile
//==============================================================================
// NuTrackN Extended format with uncertainties & goodness-of-fit metrics
//==============================================================================
bool SaveNuTrackNUcalFile(const QString &filePath,
                          const std::vector<RunCalibResult> &results,
                          QString *errorMsg)
{
    QDir().mkpath(QFileInfo(filePath).absolutePath());
    std::ofstream out(filePath.toStdString());
    if (!out.is_open()) {
        if (errorMsg) *errorMsg = QString("Could not open file for writing: %1").arg(filePath);
        return false;
    }

    const char *oldLocale = std::setlocale(LC_NUMERIC, nullptr);
    std::string prevLoc = oldLocale ? oldLocale : "C";
    std::setlocale(LC_NUMERIC, "C");

    out << "# NuTrackN Extended Uncertainty Calibration File (.ucal)\n";
    out << "# Format: Run Det NCoeff a0 a1 a2 sigma_a0 sigma_a1 sigma_a2 cov_a0_a1 s_res(keV) chi2/ndf Status\n";
    for (const auto &res : results) {
        char numBuf[384];
        std::snprintf(numBuf, sizeof(numBuf),
                      "%5d %4d %2d %11.4f %12.6f %14.6e %11.5f %12.7f %14.6e %13.5e %10.4f %9.3f  ",
                      res.runNumber, res.detectorId, res.numCoeffs,
                      res.a0, res.a1, res.a2,
                      res.sigmaA0, res.sigmaA1, res.sigmaA2, res.covA0A1,
                      res.sRes, res.chi2NDF);

        for (char *p = numBuf; *p; ++p) {
            if (*p == ',') *p = '.';
        }

        const char *statusStr = (res.status == RunCalibStatus::Success) ? "OK" :
                                (res.failureReason.isEmpty() ? "FAILED" : res.failureReason.toUtf8().constData());
        out << numBuf << statusStr << "\n";
    }

    std::setlocale(LC_NUMERIC, prevLoc.c_str());
    return true;
}

//==============================================================================
// LinearCalibration
//==============================================================================
// Computes first-order linear energy calibration coefficients A0 (intercept)
// and A1 (slope) using linear least-squares regression over N data points:
//
//   E(ch) = A(0) + A(1) * ch
//
// Formulas:
//   meanX = sum(x_i) / N,   meanY = sum(y_i) / N
//   Sxx = sum( (x_i - meanX)^2 ),   Sxy = sum( (x_i - meanX)*(y_i - meanY) )
//   A(1) = Sxy / Sxx
//   A(0) = meanY - A(1) * meanX
//==============================================================================
void LinearCalibration(const std::vector<double>& channels, const std::vector<double>& energies)
{
    const std::size_t N = channels.size();
    if (N < 2 || energies.size() != N) {
        CommandPrompt::getInstance()->appendPlainText(
            "Calibration requires at least two points.");
        return;
    }

    double sumX = 0.0, sumY = 0.0;
    for (std::size_t i = 0; i < N; ++i) {
        sumX += channels[i];
        sumY += energies[i];
    }
    const double meanX = sumX / N;
    const double meanY = sumY / N;

    double Sxx = 0.0, Sxy = 0.0;
    for (std::size_t i = 0; i < N; ++i) {
        const double dx = channels[i] - meanX;
        const double dy = energies[i] - meanY;
        Sxx += dx * dx;
        Sxy += dx * dy;
    }

    if (std::abs(Sxx) < 1e-9) {
        CommandPrompt::getInstance()->appendPlainText(
            "Error: Calibration channel points cannot be identical.");
        return;
    }

    const double slope = Sxy / Sxx;
    const double intercept = meanY - slope * meanX;

    const QString report = QString("Calibration coef :   A(0)= %1   A(1)= %2  (from %3 points, 1st order)")
                               .arg(intercept, 0, 'f', 3)
                               .arg(slope, 0, 'f', 3)
                               .arg(N);

    CommandPrompt::getInstance()->appendPlainText(report);
    std::cout << report.toStdString() << std::endl;
}

//==============================================================================
// TwoPointCalibration (legacy wrapper)
//==============================================================================
void TwoPointCalibration(const std::vector<Float_t>& puncte_calib2p,
                         double energie1,
                         double energie2)
{
    const std::size_t n = puncte_calib2p.size();
    if (n < 2) {
        CommandPrompt::getInstance()->appendPlainText(
            "Two-point calibration requires at least two points.");
        return;
    }

    const std::vector<double> chs = {
        static_cast<double>(puncte_calib2p[n - 2]),
        static_cast<double>(puncte_calib2p[n - 1])
    };
    const std::vector<double> ens = { energie1, energie2 };
    LinearCalibration(chs, ens);
}

//==============================================================================
// runTwoPointCalibrationDialog
//==============================================================================
// Launches an interactive modal dialog for an N-point first-order (linear)
// energy calibration.
//
// Candidates arrive in chronological order (oldest first). The spinbox selects
// how many of the most recent (non-removed) candidates to use; the selected
// points are shown sorted by channel. Each displayed row owns its candidate:
// the energy typed into a row stays attached to that point's channel, so
// re-sorting after changing N or editing a channel never re-pairs energies
// with the wrong channels.
//
// Rows can be edited (channel and energy) or removed (✕). Energies are
// pre-filled from previous calibrations only when a remembered point lies at
// (nearly) the same channel.
//==============================================================================
void runTwoPointCalibrationDialog(QWidget *parent,
                                  const std::vector<CalPointCandidate> &candidates,
                                  TracknHistogram *activeHistogram)
{
    if (candidates.size() < 2) {
        const QString msg = "At least two fitted peaks or markers are needed to perform energy calibration.\n";
        std::cout << msg.toStdString();
        CommandPrompt::getInstance()->appendPlainText(msg);
        return;
    }

    // Per-candidate state owned by the dialog (chronological order).
    struct Entry {
        double  channel;
        bool    fromMarker;
        QString energy;
        bool    removed = false;
    };
    std::vector<Entry> entries;
    entries.reserve(candidates.size());
    for (const CalPointCandidate &c : candidates) {
        const double rememberedEn = lookupRememberedEnergy(c.channel);
        entries.push_back({c.channel, c.fromMarker,
                           rememberedEn > 0.0 ? formatCalEnergy(rememberedEn) : QString(), false});
    }

    auto countAvailable = [&]() {
        return static_cast<int>(std::count_if(entries.begin(), entries.end(),
                                              [](const Entry &e) { return !e.removed; }));
    };

    // Construct the Qt modal dialog
    QDialog dialog(parent);
    dialog.setWindowTitle("Energy Calibration (1st Order)");
    dialog.setFont(Design::getDialogFont());
    dialog.setStyleSheet(Design::getDialogStyleSheet());

    QVBoxLayout *mainLayout = new QVBoxLayout(&dialog);
    mainLayout->setSpacing(16);
    mainLayout->setContentsMargins(20, 20, 20, 20);

    const QFont dlgFont = Design::getDialogFont();
    const int pt = dlgFont.pointSize() > 0 ? dlgFont.pointSize() : 11;

    // Top control: How many points should be used? (limited to available candidates)
    QHBoxLayout *topControlLayout = new QHBoxLayout();
    QLabel *lblHowMany = new QLabel("How many points should be used?", &dialog);
    lblHowMany->setFont(dlgFont);
    lblHowMany->setStyleSheet(QString("font-weight: bold; font-family: \"%1\"; font-size: %2pt; color: %3;")
        .arg(dlgFont.family()).arg(pt + 1).arg(Design::getDialogTextColor().name()));

    const int initialAvailable = countAvailable();
    QSpinBox *pointsSpinBox = new QSpinBox(&dialog);
    pointsSpinBox->setRange(2, initialAvailable);
    pointsSpinBox->setValue(std::min(initialAvailable, std::max(2, s_lastUsedPoints)));
    pointsSpinBox->setFixedWidth(90);

    topControlLayout->addWidget(lblHowMany);
    topControlLayout->addWidget(pointsSpinBox);
    topControlLayout->addStretch(1);
    mainLayout->addLayout(topControlLayout);

    // Container widget holding the point rows
    QWidget *rowsContainer = new QWidget(&dialog);
    QVBoxLayout *rowsLayout = new QVBoxLayout(rowsContainer);
    rowsLayout->setContentsMargins(0, 0, 0, 0);
    rowsLayout->setSpacing(8);
    mainLayout->addWidget(rowsContainer);

    // Currently displayed rows, each bound to an index into `entries`.
    struct DisplayedRow {
        int        entryIdx;
        QWidget   *widget;
        QLineEdit *chEdit;
        QLineEdit *enEdit;
    };
    std::vector<DisplayedRow> displayed;

    // Copies any text still sitting in the row widgets back into `entries`.
    auto syncFromWidgets = [&]() {
        for (const DisplayedRow &r : displayed) {
            Entry &e = entries[r.entryIdx];
            e.energy = r.enEdit->text().trimmed();
            bool ok = false;
            const double ch = r.chEdit->text().trimmed().toDouble(&ok);
            if (ok) e.channel = ch;
        }
    };

    // Indices of the N most recent non-removed entries, sorted by channel.
    auto selectedEntries = [&](int n) {
        std::vector<int> sel;
        for (int i = static_cast<int>(entries.size()) - 1; i >= 0 && static_cast<int>(sel.size()) < n; --i) {
            if (!entries[i].removed) sel.push_back(i);
        }
        std::stable_sort(sel.begin(), sel.end(), [&](int a, int b) {
            return entries[a].channel < entries[b].channel;
        });
        return sel;
    };

    std::function<void()> rebuildRows;
    // Defers a rebuild to the event loop so a row widget is never deleted inside its own signal.
    auto scheduleRebuild = [&]() {
        QTimer::singleShot(0, &dialog, [&]() { rebuildRows(); });
    };

    rebuildRows = [&]() {
        syncFromWidgets();
        for (const DisplayedRow &r : displayed) {
            r.widget->hide();
            r.widget->deleteLater();
        }
        displayed.clear();

        const int available = countAvailable();
        const std::vector<int> sel = selectedEntries(pointsSpinBox->value());
        const bool canRemove = available > 2;
        pointsSpinBox->setToolTip(QString("Max points: %1 (fitted peaks%2)")
            .arg(available)
            .arg(std::any_of(entries.begin(), entries.end(),
                             [](const Entry &e) { return e.fromMarker && !e.removed; })
                 ? " and Spacebar markers" : ""));

        for (int row = 0; row < static_cast<int>(sel.size()); ++row) {
            const int entryIdx = sel[row];
            const Entry &e = entries[entryIdx];

            QWidget *rowWidget = new QWidget(rowsContainer);
            QHBoxLayout *rowHBox = new QHBoxLayout(rowWidget);
            rowHBox->setContentsMargins(0, 3, 0, 3);
            rowHBox->setSpacing(10);

            QLabel *idxLabel = new QLabel(QString("Point %1:").arg(row + 1), rowWidget);
            idxLabel->setFixedWidth(85);
            idxLabel->setFont(dlgFont);
            idxLabel->setStyleSheet(QString("color: %1; font-weight: bold; font-family: \"%2\"; font-size: %3pt;")
                .arg(Design::getDialogAccentColor().name(), dlgFont.family()).arg(pt));

            QLabel *srcLabel = new QLabel(e.fromMarker ? "marker" : "fit", rowWidget);
            srcLabel->setFixedWidth(55);
            srcLabel->setFont(dlgFont);
            srcLabel->setToolTip(e.fromMarker ? "Channel from a Spacebar marker (integer channel)"
                                              : "Channel from a fitted peak centroid (AG / Ctrl+Click / CV)");

            QLabel *chLabel = new QLabel("Channel:", rowWidget);
            chLabel->setFont(dlgFont);
            QLineEdit *chEdit = new QLineEdit(QString::number(e.channel, 'f', 2), rowWidget);
            chEdit->setFixedWidth(140);
            chEdit->setFont(dlgFont);
            QDoubleValidator *chValidator = new QDoubleValidator(chEdit);
            chValidator->setNotation(QDoubleValidator::StandardNotation);
            chValidator->setLocale(QLocale::c());
            chEdit->setValidator(chValidator);

            QLabel *enLabel = new QLabel("Energy (keV):", rowWidget);
            enLabel->setFont(dlgFont);
            QLineEdit *enEdit = new QLineEdit(e.energy, rowWidget);
            enEdit->setFixedWidth(170);
            enEdit->setFont(dlgFont);

            QPushButton *btnRemove = new QPushButton(QString::fromUtf8("✕"), rowWidget);
            btnRemove->setFixedWidth(34);
            btnRemove->setAutoDefault(false);
            btnRemove->setEnabled(canRemove);
            btnRemove->setToolTip(canRemove ? "Remove this point from the calibration"
                                            : "At least two points are required");

            rowHBox->addWidget(idxLabel);
            rowHBox->addWidget(srcLabel);
            rowHBox->addWidget(chLabel);
            rowHBox->addWidget(chEdit);
            rowHBox->addWidget(enLabel);
            rowHBox->addWidget(enEdit);
            rowHBox->addWidget(btnRemove);
            rowHBox->addStretch(1);
            rowsLayout->addWidget(rowWidget);

            // Energy edits stay attached to this entry.
            QObject::connect(enEdit, &QLineEdit::textEdited, [&entries, entryIdx](const QString &t) {
                entries[entryIdx].energy = t.trimmed();
            });

            // Channel edits: store, offer a remembered energy if the row has none, then re-sort.
            QObject::connect(chEdit, &QLineEdit::editingFinished, [&, entryIdx, chEdit]() {
                bool ok = false;
                const double ch = chEdit->text().trimmed().toDouble(&ok);
                if (!ok || std::abs(ch - entries[entryIdx].channel) < 1e-9) return;
                syncFromWidgets();
                if (entries[entryIdx].energy.isEmpty()) {
                    const double rememberedEn = lookupRememberedEnergy(ch);
                    if (rememberedEn > 0.0) entries[entryIdx].energy = formatCalEnergy(rememberedEn);
                }
                scheduleRebuild();
            });

            // Remove: drop this point and shrink N by one (never below 2) so no other
            // point silently takes its place unless N was already at the minimum.
            QObject::connect(btnRemove, &QPushButton::clicked, [&, entryIdx]() {
                syncFromWidgets();
                entries[entryIdx].removed = true;
                const int avail = countAvailable();
                const int newN = std::min(avail, std::max(2, pointsSpinBox->value() - 1));
                {
                    const QSignalBlocker blocker(pointsSpinBox);
                    pointsSpinBox->setRange(2, std::max(2, avail));
                    pointsSpinBox->setValue(newN);
                }
                s_lastUsedPoints = newN;
                scheduleRebuild();
            });

            displayed.push_back({entryIdx, rowWidget, chEdit, enEdit});
        }

        // Focus the first empty energy field (or the first one if all are filled)
        bool focused = false;
        for (const DisplayedRow &r : displayed) {
            if (r.enEdit->text().isEmpty()) { r.enEdit->setFocus(); focused = true; break; }
        }
        if (!focused && !displayed.empty()) displayed.front().enEdit->setFocus();

        // Automatically resize the dialog to match the updated row set
        dialog.adjustSize();
    };

    // Connect spinbox value change to auto-update and resize
    QObject::connect(pointsSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), [&](int val) {
        s_lastUsedPoints = val;
        rebuildRows();
    });

    // Standard OK / Cancel buttons
    QDialogButtonBox buttonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, &dialog);
    buttonBox.setFont(dlgFont);
    mainLayout->addWidget(&buttonBox);

    QObject::connect(&buttonBox, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(&buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    // Initial build of rows
    rebuildRows();

    // Execute dialog and process calibration
    if (dialog.exec() != QDialog::Accepted) return;

    syncFromWidgets();
    const std::vector<int> sel = selectedEntries(pointsSpinBox->value());
    std::vector<double> channels;
    std::vector<double> energies;
    for (int idx : sel) {
        bool okEn = false;
        const double en = entries[idx].energy.toDouble(&okEn);
        if (!okEn || en <= 0.0) {
            const QString msg = "Error: All channel and energy fields must be filled with valid numbers (energies must be > 0).\n";
            std::cout << msg.toStdString();
            CommandPrompt::getInstance()->appendPlainText(msg);
            return;
        }
        channels.push_back(entries[idx].channel);
        energies.push_back(en);
    }

    // Perform linear regression across all N points
    LinearCalibration(channels, energies);

    // Remember (channel, energy) pairs for subsequent calibrations
    rememberCalibrationPoints(channels, energies);
    s_lastUsedPoints = static_cast<int>(channels.size());

    // Compute slope and intercept and apply to active histogram
    if (activeHistogram) {
        double sumX = 0.0, sumY = 0.0;
        for (std::size_t i = 0; i < channels.size(); ++i) {
            sumX += channels[i];
            sumY += energies[i];
        }
        const double meanX = sumX / channels.size();
        const double meanY = sumY / channels.size();

        double Sxx = 0.0, Sxy = 0.0;
        for (std::size_t i = 0; i < channels.size(); ++i) {
            const double dx = channels[i] - meanX;
            const double dy = energies[i] - meanY;
            Sxx += dx * dx;
            Sxy += dx * dy;
        }

        if (std::abs(Sxx) > 1e-9) {
            const double slope = Sxy / Sxx;
            const double intercept = meanY - slope * meanX;
            activeHistogram->SetCalibration(intercept, slope, 0.0);
            CommandPrompt::logDebug("Calibration",
                QString("Cal2P (%1 pts) applied: A(0)=%2, A(1)=%3.")
                    .arg(channels.size()).arg(intercept, 0, 'f', 4).arg(slope, 0, 'f', 6));
        }
    }
}

//==============================================================================
// runEnergyCalibrationDialog
//==============================================================================
// Full Energy Calibration Manager (EnCal):
// Supports GASP multi-detector .mcal, simple .cal tables, manual polynomial entry,
// and reference marker regression.
//==============================================================================
void runEnergyCalibrationDialog(QMainCanvas *mainCanvas, int currentDetId)
{
    if (!mainCanvas) return;
    const int sel_i = mainCanvas->SelectedElement_i;
    const int sel_j = mainCanvas->SelectedElement_j;
    TracknHistogram *activeHist = mainCanvas->getActiveTracknHistogram();
    if (!activeHist) {
        QMessageBox::warning(mainCanvas, "Energy Calibration", "No active spectrum loaded in the selected pad.");
        return;
    }

    QDialog dialog(mainCanvas);
    dialog.setWindowTitle("Energy Calibration Manager (EnCal)");
    dialog.resize(820, 600);
    dialog.setFont(Design::getDialogFont());
    dialog.setStyleSheet(Design::getDialogStyleSheet());

    QVBoxLayout *mainLayout = new QVBoxLayout(&dialog);
    mainLayout->setSpacing(12);
    mainLayout->setContentsMargins(16, 16, 16, 16);

    // --- Header Section: Active Pad Info & Current Calibration Status ---
    QGroupBox *headerBox = new QGroupBox("Target Spectrum && Calibration Status", &dialog);
    QVBoxLayout *headerLayout = new QVBoxLayout(headerBox);
    headerLayout->setContentsMargins(12, 12, 12, 12);
    headerLayout->setSpacing(8);

    const QFont calibDlgFont = Design::getDialogFont();
    const int calibPt = calibDlgFont.pointSize() > 0 ? calibDlgFont.pointSize() : 11;

    QHBoxLayout *headerRow1 = new QHBoxLayout();
    QLabel *lblTarget = new QLabel(
        QString("<b>Pad Location:</b> Row %1, Col %2 &nbsp;|&nbsp; <b>Current Spectrum Index:</b> #%3")
            .arg(sel_i).arg(sel_j).arg(mainCanvas->getCurrentSpectrumIndex()),
        headerBox);
    lblTarget->setFont(calibDlgFont);
    lblTarget->setStyleSheet(QString("color: %1; font-family: \"%2\"; font-size: %3pt;")
        .arg(Design::getDialogAccentColor().name(), calibDlgFont.family()).arg(calibPt));
    headerRow1->addWidget(lblTarget);
    headerRow1->addStretch(1);

    const bool isDarkDlg = Design::getDialogBackgroundColor().lightness() < 128;
    const QString accentHex = Design::getDialogAccentColor().name();
    const QString okHex = isDarkDlg ? "#4ade80" : "#15803d";
    const QString errHex = isDarkDlg ? "#f87171" : "#b91c1c";
    const QString dangerBg = isDarkDlg ? "#3a2020" : "#fee2e2";
    const QString dangerHover = isDarkDlg ? "#502525" : "#fecaca";
    const QString dangerBorder = isDarkDlg ? "#803030" : "#dc2626";

    QPushButton *btnDisableCalib = new QPushButton("Disable Calibration", headerBox);
    btnDisableCalib->setFont(calibDlgFont);
    btnDisableCalib->setStyleSheet(QString(
        "QPushButton { background-color: %1; color: %2; border: 1px solid %3; border-radius: 4px; padding: 5px 12px; font-weight: bold; }"
        "QPushButton:hover { background-color: %4; border-color: %2; }"
    ).arg(dangerBg, errHex, dangerBorder, dangerHover));
    btnDisableCalib->setToolTip("Removes all calibration parameters and reverts readouts to raw channel numbers.");
    headerRow1->addWidget(btnDisableCalib);
    headerLayout->addLayout(headerRow1);

    QLabel *lblStatus = new QLabel(headerBox);
    lblStatus->setFont(calibDlgFont);
    lblStatus->setStyleSheet(QString("color: %1; font-family: \"%2\"; font-size: %3pt;")
        .arg(Design::getDialogTextColor().name(), calibDlgFont.family()).arg(calibPt));
    headerLayout->addWidget(lblStatus);
    mainLayout->addWidget(headerBox);

    auto updateStatusLabel = [&]() {
        if (activeHist->IsCalibrated()) {
            const auto &segs = activeHist->GetCalibrationSegments();
            if (segs.size() > 1) {
                lblStatus->setText(QString("<b>Status:</b> <span style='color:%1; font-weight:bold;'>CALIBRATED</span> &mdash; Piecewise polynomial (%2 segments loaded).")
                    .arg(okHex).arg(segs.size()));
            } else {
                lblStatus->setText(QString("<b>Status:</b> <span style='color:%1; font-weight:bold;'>CALIBRATED</span> &mdash; Single segment: Polynomial").arg(okHex));
            }
        } else {
            lblStatus->setText(QString("<b>Status:</b> <span style='color:%1; font-weight:bold;'>UNCALIBRATED</span> &mdash; Displaying raw spectrum channels.").arg(errHex));
        }
    };
    updateStatusLabel();

    QObject::connect(btnDisableCalib, &QPushButton::clicked, [&]() {
        activeHist->ClearCalibration();
        mainCanvas->renderPeakLabels(sel_i, sel_j);
        mainCanvas->renderPeakSearchLabels(sel_i, sel_j);
        mainCanvas->updateAxisStatusLabels();
        mainCanvas->getRootCanvas()->getCanvas()->Update();
        updateStatusLabel();
        CommandPrompt::logInfo("Calibration", QString("Disabled energy calibration on pad (%1, %2).").arg(sel_i).arg(sel_j));
    });

    // --- Tab Widget ---
    QTabWidget *tabWidget = new QTabWidget(&dialog);
    mainLayout->addWidget(tabWidget, 1);

    // ==========================================
    // TAB 1: Load from File (.mcal / .cal)
    // ==========================================
    QWidget *tabFile = new QWidget();
    QVBoxLayout *tabFileLayout = new QVBoxLayout(tabFile);
    tabFileLayout->setSpacing(12);
    tabFileLayout->setContentsMargins(12, 12, 12, 12);

    QHBoxLayout *filePickerRow = new QHBoxLayout();
    QLabel *lblFilePrompt = new QLabel("Calibration File:", tabFile);
    QLineEdit *editFilePath = new QLineEdit(tabFile);
    editFilePath->setReadOnly(true);
    editFilePath->setPlaceholderText("Select a .mcal or .cal energy calibration file...");
    QPushButton *btnBrowse = new QPushButton("Browse...", tabFile);
    filePickerRow->addWidget(lblFilePrompt);
    filePickerRow->addWidget(editFilePath, 1);
    filePickerRow->addWidget(btnBrowse);
    tabFileLayout->addLayout(filePickerRow);

    QLabel *lblFormatInfo = new QLabel(tabFile);
    lblFormatInfo->setStyleSheet(QString("color: %1; font-style: italic;").arg(okHex));
    tabFileLayout->addWidget(lblFormatInfo);

    QHBoxLayout *detPickerRow = new QHBoxLayout();
    QLabel *lblDetSelect = new QLabel("Select Detector Calibration:", tabFile);
    QComboBox *comboDetectors = new QComboBox(tabFile);
    comboDetectors->setMinimumWidth(320);
    detPickerRow->addWidget(lblDetSelect);
    detPickerRow->addWidget(comboDetectors, 1);
    tabFileLayout->addLayout(detPickerRow);

    QLabel *lblSegmentsTitle = new QLabel("Calibration Segments for Selected Detector:", tabFile);
    lblSegmentsTitle->setStyleSheet(QString("font-weight: bold; color: %1;").arg(accentHex));
    tabFileLayout->addWidget(lblSegmentsTitle);

    QTableWidget *tableSegments = new QTableWidget(tabFile);
    tableSegments->setColumnCount(7);
    tableSegments->setHorizontalHeaderLabels({"Segment", "Channel Limit", "Order", "A0 (Offset)", "A1 (Slope)", "A2 (Quad)", "A3 (Cubic)"});
    tableSegments->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    tableSegments->verticalHeader()->setVisible(false);
    tableSegments->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tableSegments->setSelectionBehavior(QAbstractItemView::SelectRows);
    tabFileLayout->addWidget(tableSegments, 1);

    std::vector<CalibDetector> loadedDetectors = s_cachedDetectors;

    auto updateSegmentsTable = [&](const CalibDetector &det) {
        tableSegments->setRowCount(static_cast<int>(det.segments.size()));
        for (int s = 0; s < static_cast<int>(det.segments.size()); ++s) {
            const auto &seg = det.segments[s];
            QTableWidgetItem *itemSeg = new QTableWidgetItem(QString("#%1").arg(s + 1));
            itemSeg->setTextAlignment(Qt::AlignCenter);
            tableSegments->setItem(s, 0, itemSeg);

            QString chLim = (seg.maxChannel >= 1e8) ? "Full Range" : QString::number(seg.maxChannel, 'f', 0);
            QTableWidgetItem *itemCh = new QTableWidgetItem(chLim);
            itemCh->setTextAlignment(Qt::AlignCenter);
            tableSegments->setItem(s, 1, itemCh);

            QTableWidgetItem *itemOrd = new QTableWidgetItem(QString::number(seg.coeffs.size()));
            itemOrd->setTextAlignment(Qt::AlignCenter);
            tableSegments->setItem(s, 2, itemOrd);

            for (int k = 0; k < 4; ++k) {
                QString val = (k < static_cast<int>(seg.coeffs.size())) ? QString::number(seg.coeffs[k], 'g', 6) : "-";
                QTableWidgetItem *itemCoeff = new QTableWidgetItem(val);
                itemCoeff->setTextAlignment(Qt::AlignCenter);
                tableSegments->setItem(s, 3 + k, itemCoeff);
            }
        }
    };

    auto loadFile = [&](const QString &path) {
        QString info;
        std::vector<CalibDetector> dets;
        if (ParseCalibrationFile(path, dets, info)) {
            loadedDetectors = dets;
            s_cachedDetectors = dets;
            s_lastCalibrationFilePath = path;
            editFilePath->setText(path);
            lblFormatInfo->setText("✓ " + info);

            comboDetectors->clear();
            for (int i = 0; i < static_cast<int>(dets.size()); ++i) {
                comboDetectors->addItem(
                    (dets[i].run > 0 ? QString("Run %1, ").arg(dets[i].run) : QString()) +
                    QString("Detector %1 (Group %2, %3 segs)").arg(dets[i].detectorId).arg(dets[i].group).arg(dets[i].segments.size()),
                    dets[i].detectorId);
            }
            // Pre-select the entry for the active spectrum: its detector and the run in its file name
            // (G0.0123 -> run 123), else that detector's run-independent entry, else its first entry.
            int selectIdx = 0;
            const int activeRun = RunNumberFromSpectrumPath(activeHist->GetSourceFilePath());
            const CalibDetector *pre = findCalibrationEntry(dets, currentDetId, activeRun);
            if (pre) {
                selectIdx = static_cast<int>(pre - dets.data());
            } else {
                for (int i = 0; i < static_cast<int>(dets.size()); ++i) {
                    if (dets[i].detectorId == currentDetId) { selectIdx = i; break; }
                }
            }
            if (comboDetectors->count() > 0) {
                comboDetectors->setCurrentIndex(selectIdx);
                updateSegmentsTable(dets[selectIdx]);
            }
            return true;
        } else {
            lblFormatInfo->setText("✗ " + info);
            return false;
        }
    };

    QObject::connect(btnBrowse, &QPushButton::clicked, [&]() {
        QString remotePath;
        bool isRemote = false;
        QString path = NuFileDialog::getOpenFileName(
            &dialog, "Select Energy Calibration File", "",
            "Calibration Files (*.mcal *.cal *.dat *.txt);;All Files (*)",
            nullptr, &remotePath, &isRemote);
        if (!path.isEmpty()) {
            loadFile(path);
        }
    });

    QObject::connect(comboDetectors, QOverload<int>::of(&QComboBox::currentIndexChanged), [&](int idx) {
        if (idx >= 0 && idx < static_cast<int>(loadedDetectors.size())) {
            updateSegmentsTable(loadedDetectors[idx]);
        }
    });

    // Restore previously opened file if user explicitly selected one earlier in the session
    if (!s_lastCalibrationFilePath.isEmpty() && QFile::exists(s_lastCalibrationFilePath)) {
        loadFile(s_lastCalibrationFilePath);
    } else {
        lblFormatInfo->setText("No calibration file loaded. Click 'Browse...' to select a .mcal or .cal file.");
    }

    tabWidget->addTab(tabFile, "File Calibration (.mcal / .cal)");

    // ==========================================
    // TAB 2: Manual Coefficients
    // ==========================================
    QWidget *tabManual = new QWidget();
    QVBoxLayout *tabManualLayout = new QVBoxLayout(tabManual);
    tabManualLayout->setSpacing(14);
    tabManualLayout->setContentsMargins(16, 16, 16, 16);

    QLabel *lblManualDesc = new QLabel(
        "Direct polynomial calibration equation:<br>"
        "<b>E(ch) = A(0) + A(1)&middot;ch + A(2)&middot;ch&sup2; + A(3)&middot;ch&sup3;</b>", tabManual);
    lblManualDesc->setStyleSheet(QString("color: %1; font-size: 13px;").arg(accentHex));
    tabManualLayout->addWidget(lblManualDesc);

    QFormLayout *formManual = new QFormLayout();
    formManual->setSpacing(10);
    formManual->setLabelAlignment(Qt::AlignRight);

    double initA0 = activeHist->IsCalibrated() ? activeHist->GetCalibA0() : 0.0;
    double initA1 = activeHist->IsCalibrated() ? activeHist->GetCalibA1() : 1.0;
    double initA2 = activeHist->IsCalibrated() ? activeHist->GetCalibA2() : 0.0;
    double initA3 = 0.0;
    if (activeHist->IsCalibrated() && !activeHist->GetCalibrationSegments().empty()) {
        const auto &c = activeHist->GetCalibrationSegments()[0].coeffs;
        if (c.size() > 0) initA0 = c[0];
        if (c.size() > 1) initA1 = c[1];
        if (c.size() > 2) initA2 = c[2];
        if (c.size() > 3) initA3 = c[3];
    }

    QDoubleSpinBox *spinA0 = new QDoubleSpinBox(tabManual);
    spinA0->setRange(-1e7, 1e7);
    spinA0->setDecimals(6);
    spinA0->setSingleStep(0.1);
    spinA0->setValue(initA0);

    QDoubleSpinBox *spinA1 = new QDoubleSpinBox(tabManual);
    spinA1->setRange(-1e7, 1e7);
    spinA1->setDecimals(6);
    spinA1->setSingleStep(0.001);
    spinA1->setValue(initA1);

    QDoubleSpinBox *spinA2 = new QDoubleSpinBox(tabManual);
    spinA2->setRange(-1e7, 1e7);
    spinA2->setDecimals(9);
    spinA2->setSingleStep(1e-7);
    spinA2->setValue(initA2);

    QDoubleSpinBox *spinA3 = new QDoubleSpinBox(tabManual);
    spinA3->setRange(-1e7, 1e7);
    spinA3->setDecimals(12);
    spinA3->setSingleStep(1e-10);
    spinA3->setValue(initA3);

    formManual->addRow("A(0) Offset (keV):", spinA0);
    formManual->addRow("A(1) Slope (keV/ch):", spinA1);
    formManual->addRow("A(2) Quadratic (keV/ch²):", spinA2);
    formManual->addRow("A(3) Cubic (keV/ch³):", spinA3);
    tabManualLayout->addLayout(formManual);

    // Interactive channel-to-energy calculator
    QGroupBox *boxCalc = new QGroupBox("Interactive Calibration Tester", tabManual);
    QHBoxLayout *calcLayout = new QHBoxLayout(boxCalc);
    calcLayout->setContentsMargins(12, 12, 12, 12);
    QLabel *lblTestCh = new QLabel("Test Channel:", boxCalc);
    QDoubleSpinBox *spinTestCh = new QDoubleSpinBox(boxCalc);
    spinTestCh->setRange(0, 1e7);
    spinTestCh->setValue(1000.0);
    spinTestCh->setDecimals(1);

    QLabel *lblTestResult = new QLabel(boxCalc);
    lblTestResult->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 14px;").arg(okHex));

    auto updateTestCalculation = [&]() {
        const double ch = spinTestCh->value();
        const double a0 = spinA0->value();
        const double a1 = spinA1->value();
        const double a2 = spinA2->value();
        const double a3 = spinA3->value();
        const double energy = a0 + ch * (a1 + ch * (a2 + ch * a3));
        lblTestResult->setText(QString("Calculated Energy: %1 keV").arg(energy, 0, 'f', 3));
    };

    QObject::connect(spinTestCh, QOverload<double>::of(&QDoubleSpinBox::valueChanged), updateTestCalculation);
    QObject::connect(spinA0, QOverload<double>::of(&QDoubleSpinBox::valueChanged), updateTestCalculation);
    QObject::connect(spinA1, QOverload<double>::of(&QDoubleSpinBox::valueChanged), updateTestCalculation);
    QObject::connect(spinA2, QOverload<double>::of(&QDoubleSpinBox::valueChanged), updateTestCalculation);
    QObject::connect(spinA3, QOverload<double>::of(&QDoubleSpinBox::valueChanged), updateTestCalculation);
    updateTestCalculation();

    calcLayout->addWidget(lblTestCh);
    calcLayout->addWidget(spinTestCh);
    calcLayout->addSpacing(16);
    calcLayout->addWidget(lblTestResult);
    calcLayout->addStretch(1);
    tabManualLayout->addWidget(boxCalc);
    tabManualLayout->addStretch(1);

    tabWidget->addTab(tabManual, "Manual Polynomial");

    // ==========================================
    // TAB 3: Reference Points Regression (2P / N-Points)
    // ==========================================
    QWidget *tabPoints = new QWidget();
    QVBoxLayout *tabPointsLayout = new QVBoxLayout(tabPoints);
    tabPointsLayout->setSpacing(12);
    tabPointsLayout->setContentsMargins(14, 14, 14, 14);

    // Reference point candidates in chronological order (oldest first). Fitted centroids take
    // precedence; Spacebar markers, then G (Gauss seed) markers, are used only as fallbacks.
    enum class RefSource { Fit, Marker, GaussSeed, Manual };
    struct RefEntry {
        RefSource source;
        double    channel;     // valid only when hasChannel
        bool      hasChannel;
        QString   energy;
        bool      removed = false;
    };
    std::vector<RefEntry> refEntries;
    {
        auto addCandidate = [&](double ch, RefSource src) {
            const double rememberedEn = lookupRememberedEnergy(ch);
            refEntries.push_back({src, ch, true,
                                  rememberedEn > 0.0 ? formatCalEnergy(rememberedEn) : QString(), false});
        };
        const std::vector<Float_t> &fits = mainCanvas->getPuncteCalib2p();
        const std::vector<Double_t> &spacebars = mainCanvas->getSpacebarMarkers();
        const std::vector<Double_t> gaussSeeds = mainCanvas->getGaussCenters(sel_i, sel_j);
        if (fits.size() >= 2) {
            for (Float_t c : fits) addCandidate(c, RefSource::Fit);
        } else if (spacebars.size() >= 2) {
            for (Double_t c : spacebars) addCandidate(c, RefSource::Marker);
        } else if (gaussSeeds.size() >= 2) {
            for (Double_t c : gaussSeeds) addCandidate(c, RefSource::GaussSeed);
        } else {
            for (Float_t c : fits) addCandidate(c, RefSource::Fit);
        }
    }

    auto countCandidates = [&]() {
        return static_cast<int>(std::count_if(refEntries.begin(), refEntries.end(), [](const RefEntry &e) {
            return e.source != RefSource::Manual && !e.removed;
        }));
    };

    const int availablePoints = countCandidates();
    const int initialN = std::min(std::max(2, availablePoints), std::max(2, s_lastUsedPoints));

    QHBoxLayout *pointsTopRow = new QHBoxLayout();
    QLabel *lblNumPoints = new QLabel("Number of Reference Points:", tabPoints);
    QSpinBox *spinNumPoints = new QSpinBox(tabPoints);
    spinNumPoints->setRange(2, std::max(20, availablePoints));
    spinNumPoints->setValue(initialN);
    spinNumPoints->setFixedWidth(80);
    spinNumPoints->setToolTip(QString("%1 point(s) available from fitted peaks / markers; "
                                      "extra rows are blank for manual entry").arg(availablePoints));

    QLabel *lblPolyOrder = new QLabel("Polynomial Order:", tabPoints);
    QComboBox *comboPolyOrder = new QComboBox(tabPoints);
    comboPolyOrder->addItem("Linear (1st)", 1);
    comboPolyOrder->addItem("Quadratic (2nd)", 2);
    comboPolyOrder->addItem("Cubic (3rd)", 3);
    comboPolyOrder->setCurrentIndex(0);

    pointsTopRow->addWidget(lblNumPoints);
    pointsTopRow->addWidget(spinNumPoints);
    pointsTopRow->addSpacing(16);
    pointsTopRow->addWidget(lblPolyOrder);
    pointsTopRow->addWidget(comboPolyOrder);
    pointsTopRow->addStretch(1);
    tabPointsLayout->addLayout(pointsTopRow);

    QScrollArea *pointsScroll = new QScrollArea(tabPoints);
    pointsScroll->setWidgetResizable(true);
    pointsScroll->setFrameShape(QFrame::NoFrame);
    QWidget *pointsRowsWidget = new QWidget(pointsScroll);
    QVBoxLayout *pointsRowsLayout = new QVBoxLayout(pointsRowsWidget);
    pointsRowsLayout->setContentsMargins(0, 0, 4, 0);
    pointsRowsLayout->setSpacing(6);
    pointsRowsLayout->addStretch(1);
    pointsScroll->setWidget(pointsRowsWidget);
    tabPointsLayout->addWidget(pointsScroll, 1);

    // Currently displayed rows; each row is bound to one entry in refEntries, so channel and
    // energy always travel together when the rows are re-sorted.
    struct PointRow {
        int        entryIdx;
        QWidget   *container;
        QLineEdit *chEdit;
        QLineEdit *enEdit;
        QLabel    *resLabel;
    };
    std::vector<PointRow> pointRows;
    std::vector<double> regCoeffs = { 0.0, 1.0 };
    bool regValid = false;

    // Copies the text currently in the row widgets back into refEntries.
    auto syncPointsFromWidgets = [&]() {
        for (const PointRow &r : pointRows) {
            RefEntry &e = refEntries[r.entryIdx];
            e.energy = r.enEdit->text().trimmed();
            bool ok = false;
            const double ch = r.chEdit->text().trimmed().toDouble(&ok);
            e.hasChannel = ok;
            if (ok) e.channel = ch;
        }
    };

    // Selects N entries: the most recent non-removed candidates first, then manual rows
    // (created on demand) to make up the count. Rows with a channel are sorted ascending;
    // blank manual rows go last.
    auto selectPointEntries = [&](int n) {
        std::vector<int> sel;
        for (int i = static_cast<int>(refEntries.size()) - 1; i >= 0 && static_cast<int>(sel.size()) < n; --i) {
            if (refEntries[i].source != RefSource::Manual && !refEntries[i].removed) sel.push_back(i);
        }
        for (int i = 0; i < static_cast<int>(refEntries.size()) && static_cast<int>(sel.size()) < n; ++i) {
            if (refEntries[i].source == RefSource::Manual && !refEntries[i].removed) sel.push_back(i);
        }
        while (static_cast<int>(sel.size()) < n) {
            refEntries.push_back({RefSource::Manual, 0.0, false, QString(), false});
            sel.push_back(static_cast<int>(refEntries.size()) - 1);
        }
        std::stable_sort(sel.begin(), sel.end(), [&](int a, int b) {
            const RefEntry &ea = refEntries[a];
            const RefEntry &eb = refEntries[b];
            if (ea.hasChannel != eb.hasChannel) return ea.hasChannel;
            return ea.hasChannel && ea.channel < eb.channel;
        });
        return sel;
    };

    std::function<void()> rebuildPointRows;
    // Defers a rebuild to the event loop so a row widget is never deleted inside its own signal.
    auto schedulePointRebuild = [&]() {
        QTimer::singleShot(0, &dialog, [&]() { rebuildPointRows(); });
    };

    rebuildPointRows = [&]() {
        syncPointsFromWidgets();
        for (const PointRow &r : pointRows) {
            r.container->hide();
            r.container->deleteLater();
        }
        pointRows.clear();

        const std::vector<int> sel = selectPointEntries(spinNumPoints->value());
        for (int row = 0; row < static_cast<int>(sel.size()); ++row) {
            const int entryIdx = sel[row];
            const RefEntry &e = refEntries[entryIdx];

            QWidget *w = new QWidget(pointsRowsWidget);
            QHBoxLayout *h = new QHBoxLayout(w);
            h->setContentsMargins(0, 2, 0, 2);
            h->setSpacing(10);

            QLabel *lbl = new QLabel(QString("Point %1:").arg(row + 1), w);
            lbl->setFixedWidth(70);
            lbl->setStyleSheet(QString("color: %1; font-weight: bold;").arg(accentHex));

            QString srcText, srcTip;
            switch (e.source) {
                case RefSource::Fit:       srcText = "fit";    srcTip = "Fitted peak centroid (AG / Ctrl+Click / CV)"; break;
                case RefSource::Marker:    srcText = "marker"; srcTip = "Spacebar marker (integer channel)"; break;
                case RefSource::GaussSeed: srcText = "G mark"; srcTip = "Gauss seed marker (G)"; break;
                case RefSource::Manual:    srcText = "manual"; srcTip = "Manually entered point"; break;
            }
            QLabel *lSrc = new QLabel(srcText, w);
            lSrc->setFixedWidth(55);
            lSrc->setToolTip(srcTip);

            QLabel *lCh = new QLabel("Channel:", w);
            QLineEdit *eCh = new QLineEdit(e.hasChannel ? QString::number(e.channel, 'f', 2) : QString(), w);
            eCh->setFixedWidth(120);
            QDoubleValidator *chValidator = new QDoubleValidator(eCh);
            chValidator->setNotation(QDoubleValidator::StandardNotation);
            chValidator->setLocale(QLocale::c());
            eCh->setValidator(chValidator);

            QLabel *lEn = new QLabel("Energy (keV):", w);
            QLineEdit *eEn = new QLineEdit(e.energy, w);
            eEn->setFixedWidth(135);

            QPushButton *btnRemove = new QPushButton(QString::fromUtf8("✕"), w);
            btnRemove->setFixedWidth(34);
            btnRemove->setAutoDefault(false);
            btnRemove->setToolTip("Remove this point");

            QLabel *lRes = new QLabel("", w);
            lRes->setMinimumWidth(115);
            lRes->setStyleSheet(QString("color: %1; font-family: monospace;").arg(Design::getDialogTextColor().name()));

            // Energy edits stay attached to this entry.
            QObject::connect(eEn, &QLineEdit::textEdited, [&refEntries, &regValid, entryIdx](const QString &t) {
                refEntries[entryIdx].energy = t.trimmed();
                regValid = false;
            });
            QObject::connect(eCh, &QLineEdit::textEdited, [&regValid]() { regValid = false; });

            // Channel edits: store, offer a remembered energy if the row has none, then re-sort.
            QObject::connect(eCh, &QLineEdit::editingFinished, [&, entryIdx, eCh]() {
                bool ok = false;
                const double ch = eCh->text().trimmed().toDouble(&ok);
                const RefEntry &cur = refEntries[entryIdx];
                if (!ok || (cur.hasChannel && std::abs(ch - cur.channel) < 1e-9)) return;
                syncPointsFromWidgets();
                if (refEntries[entryIdx].energy.isEmpty()) {
                    const double rememberedEn = lookupRememberedEnergy(ch);
                    if (rememberedEn > 0.0) refEntries[entryIdx].energy = formatCalEnergy(rememberedEn);
                }
                schedulePointRebuild();
            });

            // Remove: drop this point and shrink N by one (never below 2). At N = 2, the next
            // older candidate (or a blank manual row) takes its place.
            QObject::connect(btnRemove, &QPushButton::clicked, [&, entryIdx]() {
                syncPointsFromWidgets();
                refEntries[entryIdx].removed = true;
                const int newN = std::max(2, spinNumPoints->value() - 1);
                {
                    const QSignalBlocker blocker(spinNumPoints);
                    spinNumPoints->setRange(2, std::max(20, countCandidates()));
                    spinNumPoints->setValue(newN);
                }
                schedulePointRebuild();
            });

            h->addWidget(lbl);
            h->addWidget(lSrc);
            h->addWidget(lCh);
            h->addWidget(eCh);
            h->addWidget(lEn);
            h->addWidget(eEn);
            h->addWidget(btnRemove);
            h->addWidget(lRes);
            h->addStretch(1);

            pointsRowsLayout->insertWidget(pointsRowsLayout->count() - 1, w);
            pointRows.push_back({entryIdx, w, eCh, eEn, lRes});
        }
        regValid = false;
    };

    rebuildPointRows();
    QObject::connect(spinNumPoints, QOverload<int>::of(&QSpinBox::valueChanged), [&](int) {
        rebuildPointRows();
    });
    QObject::connect(comboPolyOrder, QOverload<int>::of(&QComboBox::currentIndexChanged), [&](int) {
        regValid = false;
    });

    QLabel *lblRegResult = new QLabel(tabPoints);
    lblRegResult->setWordWrap(true);
    lblRegResult->setStyleSheet(QString("color: %1; font-weight: bold; font-size: 13px;").arg(okHex));
    tabPointsLayout->addWidget(lblRegResult);

    QPushButton *btnCalcReg = new QPushButton("Calculate Polynomial Fit", tabPoints);
    tabPointsLayout->addWidget(btnCalcReg);

    auto computeRegression = [&]() -> bool {
        // Bring the rows in line with the spinbox first (a deferred rebuild may still be pending).
        if (static_cast<int>(pointRows.size()) != spinNumPoints->value()) rebuildPointRows();
        const int n = static_cast<int>(pointRows.size());
        const int degree = comboPolyOrder->currentData().toInt();
        if (n < degree + 1) {
            lblRegResult->setText(
                QString("<span style='color:%1;'>Error: Order %2 polynomial requires at least %3 reference points.</span>")
                    .arg(errHex).arg(degree).arg(degree + 1));
            return false;
        }

        std::vector<double> chs, ens;
        for (int i = 0; i < n; ++i) {
            bool okC = false, okE = false;
            double c = pointRows[i].chEdit->text().toDouble(&okC);
            double e = pointRows[i].enEdit->text().toDouble(&okE);
            if (!okC || !okE || e <= 0.0) {
                lblRegResult->setText(
                    QString("<span style='color:%1;'>Error: Invalid channel or energy in row %2.</span>")
                        .arg(errHex).arg(i + 1));
                return false;
            }
            chs.push_back(c);
            ens.push_back(e);
        }

        // Center and scale channels u = (ch - meanX) / scaleX for well-conditioned Vandermonde normal equations
        double meanX = 0.0;
        for (double c : chs) meanX += c;
        meanX /= static_cast<double>(n);
        double scaleX = 0.0;
        for (double c : chs) scaleX = std::max(scaleX, std::abs(c - meanX));
        if (scaleX < 1e-9) {
            lblRegResult->setText(QString("<span style='color:%1;'>Error: Channels cannot be identical.</span>").arg(errHex));
            return false;
        }

        const int m = degree + 1;
        std::vector<std::vector<double>> A(m, std::vector<double>(m + 1, 0.0));
        for (int i = 0; i < n; ++i) {
            const double u = (chs[i] - meanX) / scaleX;
            std::vector<double> upow(2 * degree + 1, 1.0);
            for (int p = 1; p <= 2 * degree; ++p) upow[p] = upow[p - 1] * u;
            for (int r = 0; r < m; ++r) {
                for (int c = 0; c < m; ++c) {
                    A[r][c] += upow[r + c];
                }
                A[r][m] += upow[r] * ens[i];
            }
        }

        // Gaussian elimination with partial pivoting
        for (int col = 0; col < m; ++col) {
            int pivot = col;
            for (int r = col + 1; r < m; ++r) {
                if (std::abs(A[r][col]) > std::abs(A[pivot][col])) pivot = r;
            }
            if (std::abs(A[pivot][col]) < 1e-14) {
                lblRegResult->setText(QString("<span style='color:%1;'>Error: Singular matrix (check for duplicate channels).</span>").arg(errHex));
                return false;
            }
            std::swap(A[col], A[pivot]);
            for (int r = col + 1; r < m; ++r) {
                const double factor = A[r][col] / A[col][col];
                for (int c = col; c <= m; ++c) {
                    A[r][c] -= factor * A[col][c];
                }
            }
        }
        std::vector<double> b(m, 0.0);
        for (int r = m - 1; r >= 0; --r) {
            double sum = A[r][m];
            for (int c = r + 1; c < m; ++c) sum -= A[r][c] * b[c];
            b[r] = sum / A[r][r];
        }

        // Transform centered coefficients b[k] back to raw channel coefficients a[j]
        static const double binom[4][4] = {
            {1, 0, 0, 0},
            {1, 1, 0, 0},
            {1, 2, 1, 0},
            {1, 3, 3, 1}
        };
        std::vector<double> coeffs(m, 0.0);
        for (int k = 0; k < m; ++k) {
            const double invScalePow = std::pow(scaleX, -k);
            for (int j = 0; j <= k; ++j) {
                coeffs[j] += b[k] * invScalePow * binom[k][j] * std::pow(-meanX, k - j);
            }
        }

        regCoeffs = coeffs;
        regValid = true;
        rememberCalibrationPoints(chs, ens);
        s_lastUsedPoints = n;

        // Compute per-point residuals dE = E_lit - E_calc and RMS residual
        double sumSqRes = 0.0;
        for (int i = 0; i < n; ++i) {
            double eCalc = coeffs.back();
            for (int k = m - 2; k >= 0; --k) eCalc = coeffs[k] + chs[i] * eCalc;
            const double res = ens[i] - eCalc;
            sumSqRes += res * res;
            pointRows[i].resLabel->setText(QString("ΔE: %1%2 keV").arg(res >= 0.0 ? "+" : "").arg(res, 0, 'f', 3));
        }
        const double rmsRes = std::sqrt(sumSqRes / static_cast<double>(n));

        QString resText = QString("Fit Result: A(0)=%1, A(1)=%2")
                              .arg(coeffs[0], 0, 'f', 4)
                              .arg(coeffs[1], 0, 'f', 6);
        if (m > 2) resText += QString(", A(2)=%1").arg(coeffs[2], 0, 'g', 4);
        if (m > 3) resText += QString(", A(3)=%1").arg(coeffs[3], 0, 'g', 4);
        resText += QString("  |  RMS ΔE = %1 keV (%2 pts)").arg(rmsRes, 0, 'f', 3).arg(n);
        lblRegResult->setText(resText);
        return true;
    };

    QObject::connect(btnCalcReg, &QPushButton::clicked, [&]() {
        if (computeRegression()) {
            spinA0->setValue(regCoeffs.size() > 0 ? regCoeffs[0] : 0.0);
            spinA1->setValue(regCoeffs.size() > 1 ? regCoeffs[1] : 1.0);
            spinA2->setValue(regCoeffs.size() > 2 ? regCoeffs[2] : 0.0);
            spinA3->setValue(regCoeffs.size() > 3 ? regCoeffs[3] : 0.0);
        }
    });

    tabWidget->addTab(tabPoints, "Reference Fit (2P / N-Points)");

    // Intelligently select initial tab based on current spectrum calibration & markers
    if (activeHist->IsCalibrated()) {
        const auto &segs = activeHist->GetCalibrationSegments();
        if (segs.size() <= 1) {
            tabWidget->setCurrentIndex(1); // Manual Polynomial for single segment
        } else {
            tabWidget->setCurrentIndex(0); // File tab for multi-segment piecewise
        }
    } else if (availablePoints >= 2) {
        tabWidget->setCurrentIndex(2); // Reference Fit if reference markers exist
    } else if (!loadedDetectors.empty()) {
        tabWidget->setCurrentIndex(0); // File tab if file was previously loaded
    } else {
        tabWidget->setCurrentIndex(1); // Default to Manual Polynomial
    }

    // --- Bottom Action Buttons ---
    QHBoxLayout *actionLayout = new QHBoxLayout();
    actionLayout->setSpacing(10);

    QPushButton *btnApplyActive = new QPushButton("✓ Apply to Active Spectrum", &dialog);
    btnApplyActive->setFont(Design::getDialogFont());

    QPushButton *btnApplyAll = new QPushButton("Apply to All Open Spectra", &dialog);
    btnApplyAll->setFont(Design::getDialogFont());

    QPushButton *btnSave = new QPushButton("Save...", &dialog);
    btnSave->setFont(Design::getDialogFont());
    btnSave->setToolTip("Save calibration parameters to an .mcal or .cal file.");

    QPushButton *btnClose = new QPushButton("Close", &dialog);
    btnClose->setFont(Design::getDialogFont());

    actionLayout->addWidget(btnApplyActive);
    actionLayout->addWidget(btnApplyAll);
    actionLayout->addWidget(btnSave);
    actionLayout->addStretch(1);
    actionLayout->addWidget(btnClose);
    mainLayout->addLayout(actionLayout);

    // Apply helper: takes calibration segments and applies them to a target pad
    auto applySegmentsToPad = [&](int row, int col, const std::vector<CalibSegment> &segs) {
        if (row < 1 || row > mainCanvas->maxElement_i || col < 1 || col > mainCanvas->maxElement_j) return;
        TracknHistogram *h = dynamic_cast<TracknHistogram*>(mainCanvas->HijF[row][col]);
        if (!h) return;
        h->SetSegmentedCalibration(segs);
        mainCanvas->renderPeakLabels(row, col);
        mainCanvas->renderPeakSearchLabels(row, col);
    };

    // Helper to get currently active tab's segments
    auto getCurrentTabSegments = [&]() -> std::vector<CalibSegment> {
        const int tabIdx = tabWidget->currentIndex();
        std::vector<CalibSegment> segs;
        if (tabIdx == 0) { // File tab
            int comboIdx = comboDetectors->currentIndex();
            if (comboIdx >= 0 && comboIdx < static_cast<int>(loadedDetectors.size())) {
                segs = loadedDetectors[comboIdx].segments;
            }
        } else if (tabIdx == 1) { // Manual tab
            CalibSegment s;
            s.maxChannel = 1e9;
            s.coeffs = { spinA0->value(), spinA1->value(), spinA2->value(), spinA3->value() };
            segs.push_back(s);
        } else if (tabIdx == 2) { // Fit tab (always recompute so row edits are never stale)
            if (computeRegression() && regValid) {
                CalibSegment s;
                s.maxChannel = 1e9;
                s.coeffs = regCoeffs;
                segs.push_back(s);
            }
        }
        return segs;
    };

    auto formatSegCoeffs = [](const std::vector<CalibSegment> &segs) -> QString {
        if (segs.empty() || segs[0].coeffs.empty()) return QString();
        QStringList parts;
        const auto &c = segs[0].coeffs;
        for (std::size_t k = 0; k < c.size(); ++k) {
            if (k >= 2 && std::abs(c[k]) < 1e-18) continue;
            parts << QString("A(%1)=%2").arg(k).arg(c[k], 0, (k < 2) ? 'f' : 'g', (k == 0) ? 4 : ((k == 1) ? 6 : 4));
        }
        return parts.join(", ");
    };

    // Connect Apply to Active Spectrum
    QObject::connect(btnApplyActive, &QPushButton::clicked, [&]() {
        std::vector<CalibSegment> segs = getCurrentTabSegments();
        if (segs.empty()) {
            QMessageBox::warning(&dialog, "EnCal", "No valid calibration segments available to apply.");
            return;
        }
        applySegmentsToPad(sel_i, sel_j, segs);
        mainCanvas->updateAxisStatusLabels();
        mainCanvas->getRootCanvas()->getCanvas()->Update();
        updateStatusLabel();

        const QString coeffStr = formatSegCoeffs(segs);
        QString logMsg = (segs.size() == 1 && !coeffStr.isEmpty())
            ? QString("Energy Calibration applied to Pad (%1, %2): %3").arg(sel_i).arg(sel_j).arg(coeffStr)
            : QString("Energy Calibration applied to Pad (%1, %2): %3 segments (%4)").arg(sel_i).arg(sel_j).arg(segs.size()).arg(coeffStr);
        CommandPrompt::logInfo("Calibration", logMsg);
    });

    // Connect Apply to All Open Spectra
    QObject::connect(btnApplyAll, &QPushButton::clicked, [&]() {
        const int tabIdx = tabWidget->currentIndex();
        if (tabIdx == 0 && !loadedDetectors.empty()) {
            // Calibration file: each pad gets the entry of ITS spectrum, identified by detector
            // (spectrum number in a GASP multi-spectrum file, e.g. G0.0123#5) and run (the file
            // name's extension, 123). Pads that cannot be identified or matched are left unchanged.
            int applied = 0;
            QStringList skipped;
            for (int z = 1; z <= mainCanvas->maxElement_i; ++z) {
                for (int g = 1; g <= mainCanvas->maxElement_j; ++g) {
                    TracknHistogram *h = dynamic_cast<TracknHistogram*>(mainCanvas->HijF[z][g]);
                    if (!h) continue;
                    if (h->GetSourceFilePath().empty() && h->GetEntries() == 0) continue;   // empty pad
                    if (!h->IsFromMultiSpectrumFile()) {
                        skipped << QString("pad (%1, %2): not a spectrum from a multi-spectrum file").arg(z).arg(g);
                        continue;
                    }
                    const int det = h->GetSpectrumIndex();
                    const int run = RunNumberFromSpectrumPath(h->GetSourceFilePath());
                    const CalibDetector *match = findCalibrationEntry(loadedDetectors, det, run);
                    if (!match) {
                        skipped << (run >= 0
                            ? QString("pad (%1, %2): no entry for detector %3, run %4").arg(z).arg(g).arg(det).arg(run)
                            : QString("pad (%1, %2): no entry for detector %3").arg(z).arg(g).arg(det));
                        continue;
                    }
                    applySegmentsToPad(z, g, match->segments);
                    ++applied;
                }
            }
            if (applied == 0) {
                QMessageBox::warning(&dialog, "Apply to All Open Spectra",
                    QString("No spectrum was calibrated.\n\n%1\n\n"
                            "Each pad is matched by its detector (the spectrum number in a multi-spectrum file, "
                            "e.g. G0.0123#5) and run (the file name's extension). 2D-matrix projections and "
                            "single-spectrum files cannot be matched: use Apply to Active Spectrum.")
                        .arg(skipped.isEmpty() ? QString("No spectra are open.") : skipped.join("\n")));
                return;
            }
            CommandPrompt::logInfo("Calibration",
                QString("Applied calibrations from %1 to %2 pad%3, matched by detector and run.")
                    .arg(editFilePath->text()).arg(applied).arg(applied == 1 ? "" : "s"));
            if (!skipped.isEmpty()) {
                CommandPrompt::logWarning("Calibration",
                    QString("Left unchanged: %1.").arg(skipped.join("; ")));
            }
        } else {
            // Single calibration applied to all pads
            std::vector<CalibSegment> segs = getCurrentTabSegments();
            if (segs.empty()) {
                QMessageBox::warning(&dialog, "EnCal", "No valid calibration segments to apply.");
                return;
            }
            for (int z = 1; z <= mainCanvas->maxElement_i; ++z) {
                for (int g = 1; g <= mainCanvas->maxElement_j; ++g) {
                    applySegmentsToPad(z, g, segs);
                }
            }
            const QString coeffStr = formatSegCoeffs(segs);
            CommandPrompt::logInfo("Calibration",
                coeffStr.isEmpty()
                    ? QString("Applied energy calibration to all open pads.")
                    : QString("Applied energy calibration to all open pads: %1").arg(coeffStr));
        }

        mainCanvas->updateAxisStatusLabels();
        mainCanvas->getRootCanvas()->getCanvas()->Update();
        updateStatusLabel();
    });

    // Connect Save
    QObject::connect(btnSave, &QPushButton::clicked, [&]() {
        QString remotePath;
        bool isRemote = false;
        QString savePath = NuFileDialog::getSaveFileName(
            &dialog, "Save Calibration File", "calibration.cal",
            "GASP Multi-detector (*.mcal);;Calibration Table (*.cal);;All Files (*)",
            nullptr, &remotePath, &isRemote, -1, false);   // existing files: SaveCalibrationWithPrompt asks
        if (savePath.isEmpty()) return;

        std::vector<CalibDetector> detsToSave;
        if (!loadedDetectors.empty() && tabWidget->currentIndex() == 0) {
            detsToSave = loadedDetectors;
        } else {
            CalibDetector det;
            det.group = 1;
            det.detectorId = currentDetId;
            det.run = std::max(0, RunNumberFromSpectrumPath(activeHist->GetSourceFilePath()));   // G0.0123 -> 123
            det.segments = getCurrentTabSegments();
            if (det.segments.empty() && activeHist->IsCalibrated()) {
                det.segments = activeHist->GetCalibrationSegments();
            }
            if (det.segments.empty()) {
                QMessageBox::warning(&dialog, "Save Calibration", "No valid calibration parameters available to save.");
                return;
            }
            detsToSave.push_back(det);
        }

        QString summary;
        if (SaveCalibrationWithPrompt(&dialog, savePath, remotePath, isRemote, detsToSave, &summary)) {
            const QString shown = isRemote ? remotePath : savePath;
            CommandPrompt::logInfo("Calibration", QString("Calibration file %1: %2.").arg(shown, summary));
            QMessageBox::information(&dialog, "Save Calibration",
                                     QString("Calibration saved to:\n%1\n\n%2.").arg(shown, summary));
        }
    });

    QObject::connect(btnClose, &QPushButton::clicked, &dialog, &QDialog::accept);

    dialog.exec();
}
