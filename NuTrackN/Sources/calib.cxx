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
#include <QFileInfo>
#include "NuFileDialog.h"

//==============================================================================
// Persistent energy memory retained across calibration dialog sessions
//==============================================================================
static std::vector<double> s_rememberedEnergies;
static int s_lastUsedPoints = 2; // Defaults to 2 on first use after program start
static QString s_lastCalibrationFilePath;
static std::vector<CalibDetector> s_cachedDetectors;

//==============================================================================
// ParseCalibrationFile
//==============================================================================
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
        outDetectors = mcalDets;
        outFormatInfo = QString("GASP Multi-detector format (%1 detectors, piecewise)").arg(mcalDets.size());
        return true;
    }

    // Format 2: Simple multi-detector table: "detId a0 a1 [a2] [a3]..."
    // Require >= 2 rows and non-negative integer detId in column 0 so single-detector
    // 1-line polynomial files ("a0 a1 [a2] [a3]") fall through cleanly to Format 3.
    bool isTable = (lines.size() >= 2);
    std::vector<CalibDetector> tableDets;
    if (isTable) {
        for (const auto &ln : lines) {
            std::istringstream iss(ln);
            std::vector<double> tokens;
            double val;
            while (iss >> val) tokens.push_back(val);
            const bool validDetId = (!tokens.empty() && tokens[0] >= 0.0 &&
                                     std::abs(tokens[0] - std::round(tokens[0])) < 1e-6);
            if (tokens.size() >= 3 && validDetId) {
                CalibDetector det;
                det.group = 1;
                det.detectorId = static_cast<int>(std::round(tokens[0]));
                det.numSegments = 1;
                CalibSegment seg;
                seg.maxChannel = 1e9;
                for (size_t i = 1; i < tokens.size(); ++i) {
                    seg.coeffs.push_back(tokens[i]);
                }
                det.segments.push_back(seg);
                tableDets.push_back(det);
            } else {
                isTable = false;
                break;
            }
        }
    }

    if (isTable && !tableDets.empty()) {
        outDetectors = tableDets;
        outFormatInfo = QString("Multi-detector table (%1 detectors)").arg(tableDets.size());
        return true;
    }

    // Format 3: Single detector polynomial: "a0 a1 [a2] [a3]..."
    std::istringstream iss(lines[0]);
    std::vector<double> tokens;
    double val;
    while (iss >> val) tokens.push_back(val);
    if (tokens.size() >= 2) {
        CalibDetector det;
        det.group = 1;
        det.detectorId = 0;
        det.numSegments = 1;
        CalibSegment seg;
        seg.maxChannel = 1e9;
        for (double c : tokens) seg.coeffs.push_back(c);
        det.segments.push_back(seg);
        outDetectors.push_back(det);
        outFormatInfo = QString("Single detector polynomial (%1 coeffs)").arg(tokens.size());
        return true;
    }

    outFormatInfo = "Unrecognized calibration file format.";
    return false;
}

//==============================================================================
// SaveCalibrationFile
//==============================================================================
bool SaveCalibrationFile(const QString &filePath,
                         const std::vector<CalibDetector> &detectors,
                         bool isMcalFormat)
{
    QDir().mkpath(QFileInfo(filePath).absolutePath());
    std::ofstream out(filePath.toStdString());
    if (!out.is_open()) return false;

    if (isMcalFormat) {
        out << "! GASPware Multi-detector Calibration File\n";
        out << "! Format: group detId numSegments [order a0 a1 a2 a3 chMax]...\n";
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
        out << "# Energy Calibration Coefficients\n";
        for (const auto &det : detectors) {
            if (detectors.size() > 1) {
                out << det.detectorId << " ";
            }
            for (const auto &seg : det.segments) {
                for (double c : seg.coeffs) {
                    out << std::scientific << std::setprecision(6) << c << " ";
                }
            }
            out << "\n";
        }
    }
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
// Launches an interactive modal dialog allowing the user to select how many
// points to calibrate on (N >= 2). As the point count changes, the dialog
// automatically resizes and dynamically populates input rows for each point.
//
// Defaults to 2 points on the first use after program launch, and subsequently
// defaults to the previously used point count.
//
// Channels are pre-populated from the user's marked peaks, while energies are
// pre-filled from memory when available. Computes a first-order (linear)
// calibration fit over all N points.
//==============================================================================
void runTwoPointCalibrationDialog(QWidget *parent,
                                  const std::vector<Float_t> &puncte_calib2p,
                                  TracknHistogram *activeHistogram)
{
    if (puncte_calib2p.size() < 2) {
        const QString msg = "At least two markers are needed to perform energy calibration.\n";
        std::cout << msg.toStdString();
        CommandPrompt::getInstance()->appendPlainText(msg);
        return;
    }

    const int availableMarkers = static_cast<int>(puncte_calib2p.size());
    // Default to 2 on first use after launch, then default to the previously used value (capped at available markers)
    const int initialPoints = std::min(availableMarkers, std::max(2, s_lastUsedPoints));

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

    // Top control: How many points should be used? (limited to available markers)
    QHBoxLayout *topControlLayout = new QHBoxLayout();
    QLabel *lblHowMany = new QLabel("How many points should be used?", &dialog);
    lblHowMany->setFont(dlgFont);
    lblHowMany->setStyleSheet(QString("font-weight: bold; font-family: \"%1\"; font-size: %2pt; color: %3;")
        .arg(dlgFont.family()).arg(pt + 1).arg(Design::getDialogTextColor().name()));

    QSpinBox *pointsSpinBox = new QSpinBox(&dialog);
    pointsSpinBox->setRange(2, availableMarkers);
    pointsSpinBox->setValue(initialPoints);
    pointsSpinBox->setFixedWidth(90);
    pointsSpinBox->setToolTip(QString("Max points: %1 (from currently marked/fitted peaks)").arg(availableMarkers));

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

    // Row representation
    struct PointRowWidgets {
        QWidget   *widget = nullptr;
        QLabel    *idxLabel = nullptr;
        QLineEdit *chEdit = nullptr;
        QLineEdit *enEdit = nullptr;
    };
    std::vector<PointRowWidgets> rows;

    // Lambda to update and resize row fields dynamically
    auto updateRows = [&](int nPoints) {
        // Collect the last nPoints from puncte_calib2p and sort ascending by channel
        std::vector<Float_t> sortedMarkers;
        if (availableMarkers >= nPoints) {
            sortedMarkers.assign(puncte_calib2p.end() - nPoints, puncte_calib2p.end());
        } else {
            sortedMarkers = puncte_calib2p;
        }
        std::sort(sortedMarkers.begin(), sortedMarkers.end());

        // Allocate new row widgets if necessary
        while (static_cast<int>(rows.size()) < nPoints) {
            const int idx = static_cast<int>(rows.size());
            QWidget *rowWidget = new QWidget(rowsContainer);
            QHBoxLayout *rowHBox = new QHBoxLayout(rowWidget);
            rowHBox->setContentsMargins(0, 3, 0, 3);
            rowHBox->setSpacing(10);

            QLabel *idxLabel = new QLabel(QString("Point %1:").arg(idx + 1), rowWidget);
            idxLabel->setFixedWidth(85);
            idxLabel->setFont(dlgFont);
            idxLabel->setStyleSheet(QString("color: %1; font-weight: bold; font-family: \"%2\"; font-size: %3pt;")
                .arg(Design::getDialogAccentColor().name(), dlgFont.family()).arg(pt));

            QLabel *chLabel = new QLabel("Channel:", rowWidget);
            chLabel->setFont(dlgFont);
            QLineEdit *chEdit = new QLineEdit(rowWidget);
            chEdit->setFixedWidth(140);
            chEdit->setReadOnly(true);
            chEdit->setFocusPolicy(Qt::NoFocus);
            chEdit->setFont(dlgFont);

            QLabel *enLabel = new QLabel("Energy (keV):", rowWidget);
            enLabel->setFont(dlgFont);
            QLineEdit *enEdit = new QLineEdit(rowWidget);
            enEdit->setFixedWidth(170);
            enEdit->setFont(dlgFont);

            rowHBox->addWidget(idxLabel);
            rowHBox->addWidget(chLabel);
            rowHBox->addWidget(chEdit);
            rowHBox->addWidget(enLabel);
            rowHBox->addWidget(enEdit);
            rowHBox->addStretch(1);

            rowsLayout->addWidget(rowWidget);
            rows.push_back({rowWidget, idxLabel, chEdit, enEdit});
        }

        // Update values and visibility
        for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
            if (i < nPoints) {
                rows[i].widget->show();
                rows[i].idxLabel->setText(QString("Point %1:").arg(i + 1));

                // Pre-fill channel from sorted markers if available
                if (i < static_cast<int>(sortedMarkers.size())) {
                    rows[i].chEdit->setText(QString::number(sortedMarkers[i], 'f', 2));
                }

                // Pre-fill energy from persistent memory if available
                if (i < static_cast<int>(s_rememberedEnergies.size()) && s_rememberedEnergies[i] > 0.0) {
                    rows[i].enEdit->setText(QString::number(s_rememberedEnergies[i], 'f', 2));
                }
            } else {
                rows[i].widget->hide();
            }
        }

        // Automatically resize the dialog to match the updated row set
        dialog.adjustSize();
    };

    // Connect spinbox value change to auto-update and resize
    QObject::connect(pointsSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), [&](int val) {
        s_lastUsedPoints = val;
        updateRows(val);
    });

    // Initial build of rows
    updateRows(initialPoints);

    // Standard OK / Cancel buttons
    QDialogButtonBox buttonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal, &dialog);
    buttonBox.setFont(dlgFont);
    mainLayout->addWidget(&buttonBox);

    QObject::connect(&buttonBox, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    QObject::connect(&buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    // Focus first energy field
    if (!rows.empty() && rows[0].enEdit) {
        rows[0].enEdit->setFocus();
        rows[0].enEdit->selectAll();
    }

    // Execute dialog and process calibration
    if (dialog.exec() == QDialog::Accepted) {
        const int nPoints = pointsSpinBox->value();
        std::vector<double> channels;
        std::vector<double> energies;
        bool allValid = true;

        for (int i = 0; i < nPoints; ++i) {
            bool okCh = false, okEn = false;
            const double ch = rows[i].chEdit->text().toDouble(&okCh);
            const double en = rows[i].enEdit->text().toDouble(&okEn);

            if (!okCh || !okEn || en <= 0.0) {
                allValid = false;
                break;
            }
            channels.push_back(ch);
            energies.push_back(en);
        }

        if (!allValid) {
            const QString msg = "Error: All channel and energy fields must be filled with valid numbers (energies must be > 0).\n";
            std::cout << msg.toStdString();
            CommandPrompt::getInstance()->appendPlainText(msg);
            return;
        }

        // Perform linear regression across all N points
        LinearCalibration(channels, energies);

        // Store entered energies in memory for subsequent calibrations
        s_rememberedEnergies = energies;
        s_lastUsedPoints = nPoints;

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
    QGroupBox *headerBox = new QGroupBox("Target Spectrum & Calibration Status", &dialog);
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
            int selectIdx = 0;
            for (int i = 0; i < static_cast<int>(dets.size()); ++i) {
                comboDetectors->addItem(
                    QString("Detector %1 (Group %2, %3 segs)").arg(dets[i].detectorId).arg(dets[i].group).arg(dets[i].segments.size()),
                    dets[i].detectorId);
                if (dets[i].detectorId == currentDetId) {
                    selectIdx = i;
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

    std::vector<Float_t> refMarkers = mainCanvas->getPuncteCalib2p();
    if (refMarkers.size() < 2 && mainCanvas->getSpacebarMarkers().size() >= 2) {
        refMarkers.clear();
        for (Double_t sm : mainCanvas->getSpacebarMarkers()) {
            refMarkers.push_back(static_cast<Float_t>(sm));
        }
    }
    if (refMarkers.size() < 2 && mainCanvas->getGaussCenters(sel_i, sel_j).size() >= 2) {
        refMarkers.clear();
        for (Double_t gc : mainCanvas->getGaussCenters(sel_i, sel_j)) {
            refMarkers.push_back(static_cast<Float_t>(gc));
        }
    }

    const int availablePoints = static_cast<int>(refMarkers.size());
    const int initialN = std::min(std::max(2, availablePoints), std::max(2, s_lastUsedPoints));

    QHBoxLayout *pointsTopRow = new QHBoxLayout();
    QLabel *lblNumPoints = new QLabel("Number of Reference Points:", tabPoints);
    QSpinBox *spinNumPoints = new QSpinBox(tabPoints);
    spinNumPoints->setRange(2, std::max(20, availablePoints));
    spinNumPoints->setValue(initialN);
    spinNumPoints->setFixedWidth(80);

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

    struct PointRow {
        QWidget *container;
        QLineEdit *chEdit;
        QLineEdit *enEdit;
        QLabel *resLabel;
        bool userEditedCh{false};
        bool userEditedEn{false};
    };
    std::vector<PointRow> pointRows;
    std::vector<double> regCoeffs = { 0.0, 1.0 };
    bool regValid = false;

    auto updatePointRows = [&](int n) {
        std::vector<Float_t> sorted = refMarkers;
        if (static_cast<int>(sorted.size()) > n) {
            sorted.assign(sorted.end() - n, sorted.end());
        }
        std::sort(sorted.begin(), sorted.end());

        while (static_cast<int>(pointRows.size()) < n) {
            int idx = static_cast<int>(pointRows.size());
            QWidget *w = new QWidget(pointsRowsWidget);
            QHBoxLayout *h = new QHBoxLayout(w);
            h->setContentsMargins(0, 2, 0, 2);
            h->setSpacing(10);

            QLabel *lbl = new QLabel(QString("Point %1:").arg(idx + 1), w);
            lbl->setFixedWidth(70);
            lbl->setStyleSheet(QString("color: %1; font-weight: bold;").arg(accentHex));

            QLabel *lCh = new QLabel("Channel:", w);
            QLineEdit *eCh = new QLineEdit(w);
            eCh->setFixedWidth(120);

            QLabel *lEn = new QLabel("Energy (keV):", w);
            QLineEdit *eEn = new QLineEdit(w);
            eEn->setFixedWidth(135);

            QLabel *lRes = new QLabel("", w);
            lRes->setMinimumWidth(115);
            lRes->setStyleSheet(QString("color: %1; font-family: monospace;").arg(Design::getDialogTextColor().name()));

            QObject::connect(eCh, &QLineEdit::textEdited, [&pointRows, &regValid, idx]() {
                if (idx < static_cast<int>(pointRows.size())) pointRows[idx].userEditedCh = true;
                regValid = false;
            });
            QObject::connect(eEn, &QLineEdit::textEdited, [&pointRows, &regValid, idx]() {
                if (idx < static_cast<int>(pointRows.size())) pointRows[idx].userEditedEn = true;
                regValid = false;
            });

            h->addWidget(lbl);
            h->addWidget(lCh);
            h->addWidget(eCh);
            h->addWidget(lEn);
            h->addWidget(eEn);
            h->addWidget(lRes);
            h->addStretch(1);

            pointsRowsLayout->insertWidget(pointsRowsLayout->count() - 1, w);
            pointRows.push_back({w, eCh, eEn, lRes, false, false});
        }

        for (int i = 0; i < static_cast<int>(pointRows.size()); ++i) {
            if (i < n) {
                pointRows[i].container->show();
                if (!pointRows[i].userEditedCh) {
                    if (i < static_cast<int>(sorted.size())) {
                        pointRows[i].chEdit->setText(QString::number(sorted[i], 'f', 2));
                    } else {
                        pointRows[i].chEdit->clear();
                    }
                }
                if (!pointRows[i].userEditedEn) {
                    if (i < static_cast<int>(s_rememberedEnergies.size()) && s_rememberedEnergies[i] > 0.0) {
                        pointRows[i].enEdit->setText(QString::number(s_rememberedEnergies[i], 'f', 2));
                    } else {
                        pointRows[i].enEdit->clear();
                    }
                }
                pointRows[i].resLabel->clear();
            } else {
                pointRows[i].container->hide();
            }
        }
        regValid = false;
    };

    updatePointRows(initialN);
    QObject::connect(spinNumPoints, QOverload<int>::of(&QSpinBox::valueChanged), [&](int v) {
        updatePointRows(v);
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
        const int n = spinNumPoints->value();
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
        s_rememberedEnergies = ens;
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
        if (tabIdx == 0 && loadedDetectors.size() > 1) {
            // Multi-detector file mode: match detector ID to spectrum index or sequential cell!
            for (int z = 1; z <= mainCanvas->maxElement_i; ++z) {
                for (int g = 1; g <= mainCanvas->maxElement_j; ++g) {
                    TracknHistogram *h = dynamic_cast<TracknHistogram*>(mainCanvas->HijF[z][g]);
                    if (!h) continue;
                    // Try to match detector by pad order or index
                    int targetDetId = (z - 1) * mainCanvas->maxElement_j + g - 1;
                    const CalibDetector *matchDet = nullptr;
                    for (const auto &d : loadedDetectors) {
                        if (d.detectorId == targetDetId) {
                            matchDet = &d;
                            break;
                        }
                    }
                    if (!matchDet && !loadedDetectors.empty()) {
                        matchDet = &loadedDetectors[0];
                    }
                    if (matchDet) {
                        applySegmentsToPad(z, g, matchDet->segments);
                    }
                }
            }
            CommandPrompt::logInfo("Calibration",
                QString("Applied multi-detector calibration to all pads from %1.").arg(editFilePath->text()));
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
            nullptr, &remotePath, &isRemote);
        if (savePath.isEmpty()) return;

        bool isMcal = savePath.endsWith(".mcal", Qt::CaseInsensitive);
        std::vector<CalibDetector> detsToSave;
        if (!loadedDetectors.empty() && tabWidget->currentIndex() == 0) {
            detsToSave = loadedDetectors;
        } else {
            CalibDetector det;
            det.group = 1;
            det.detectorId = currentDetId;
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

        if (SaveCalibrationFile(savePath, detsToSave, isMcal)) {
            if (isRemote && !remotePath.isEmpty()) {
                NuFileDialog::finishRemoteSave(savePath, remotePath, nullptr, &dialog);
            }
            CommandPrompt::logInfo("Calibration",
                QString("Saved energy calibration (%1) to %2.")
                    .arg(isMcal ? "mcal" : "cal", isRemote ? remotePath : savePath));
            QMessageBox::information(&dialog, "Save Calibration", "Calibration successfully saved to:\n" + (isRemote ? remotePath : savePath));
        } else {
            QMessageBox::critical(&dialog, "Save Calibration", "Failed to save calibration file.");
        }
    });

    QObject::connect(btnClose, &QPushButton::clicked, &dialog, &QDialog::accept);

    dialog.exec();
}
