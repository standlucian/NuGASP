#include "AutoCalibDialog.h"
#include "canvas.h"
#include "PeakFit.h"
#include "tracknhistogram.h"
#include "Design.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QComboBox>
#include <QRadioButton>
#include <QButtonGroup>
#include <QLineEdit>
#include <QDoubleSpinBox>
#include <QTableWidget>
#include <QHeaderView>
#include <QPushButton>
#include <QFileDialog>
#include <QMessageBox>
#include <QFile>
#include <QTextStream>
#include "NuFileDialog.h"
#include <algorithm>
#include <cmath>
#include <tuple>

AutoCalibDialog::AutoCalibDialog(QMainCanvas *mainCanvas, QWidget *parent)
    : QDialog(parent), m_mainCanvas(mainCanvas)
{
    setWindowTitle(tr("Automatic Energy Calibration (AK)"));
    resize(680, 620);
    setFont(Design::getDialogFont());
    setStyleSheet(Design::getDialogStyleSheet());

    initIsotopes();
    setupUI();
}

void AutoCalibDialog::initIsotopes()
{
    // Standard multi-line calibration sources (line selection from the legacy Xtrackn catalog; 1-line 137Cs omitted since >=2 lines are required)
    // Energies and uncertainties from NNDC NuDat 3 (ENSDF), retrieved 2026-12-09.
    // 226Ra entry uses the 226Ra line plus its in-equilibrium daughters 214Pb and 214Bi.
    // 22Na 511 keV is annihilation radiation (electron rest energy), not an ENSDF gamma line.
    m_isotopes = {
        { "60Co  (1173.2, 1332.5 keV)",
          { 1173.228, 1332.492 }, { 0.003, 0.004 } },

        { "152Eu (121.8, 244.7, 344.3, 778.9, 964.1, 1112.1, 1408.0 keV)",
          { 121.7817, 244.6974, 344.2785, 411.1165, 443.9606, 778.9045, 867.380, 964.057, 1085.837, 1089.737, 1112.076, 1299.142, 1408.013 },
          { 0.0003, 0.0008, 0.0012, 0.0012, 0.0016, 0.0024, 0.003, 0.005, 0.010, 0.005, 0.003, 0.008, 0.003 } },

        // 79.6 keV omitted: weak (~2.6%) and unresolved from the strong 81.0 keV line, so the
        // peak search finds a single 81.0 keV peak that 79.6 keV could otherwise claim.
        { "133Ba (53.2, 81.0, 160.6, 223.2, 276.4, 302.9, 356.0, 383.8 keV)",
          { 53.1622, 80.9979, 160.6120, 223.2368, 276.3989, 302.8508, 356.0129, 383.8485 },
          { 0.0006, 0.0011, 0.0016, 0.0013, 0.0012, 0.0005, 0.0007, 0.0012 } },

        { "88Y   (898.0, 1836.1, 2734.0 keV)",
          { 898.042, 1836.063, 2734.0 }, { 0.003, 0.012, 0.5 } },

        { "22Na  (511.0, 1274.5 keV)",
          { 510.999, 1274.537 }, { 0.001, 0.007 } },

        { "56Co  (846.8, 1238.3, ..., 3548.1 keV)",
          { 846.770, 977.372, 1037.843, 1175.101, 1238.288, 1360.212, 1771.357, 2015.215, 2034.791, 2598.500, 3009.645, 3202.029, 3253.503, 3273.079, 3451.232, 3548.05 },
          { 0.002, 0.005, 0.004, 0.004, 0.003, 0.004, 0.004, 0.005, 0.005, 0.004, 0.004, 0.008, 0.004, 0.004, 0.004, 0.06 } },

        { "57Co  (14.4, 122.1, 136.5 keV)",
          { 14.4129, 122.06065, 136.47356 }, { 0.0006, 0.00012, 0.00029 } },

        { "134Cs (475.4, 563.2, 569.3, 604.7, 795.9, 802.0, 1038.6, 1168.0, 1365.2 keV)",
          { 475.365, 563.246, 569.331, 604.721, 795.864, 801.953, 1038.610, 1167.968, 1365.185 },
          { 0.002, 0.005, 0.003, 0.002, 0.004, 0.004, 0.007, 0.005, 0.007 } },

        { "226Ra (186.2, 242.0, 295.2, 351.9, 609.3, ..., 2447.7 keV)",
          { 186.211, 241.995, 295.224, 351.9320, 609.321, 768.360, 934.056, 1120.294, 1238.122, 1377.669, 1509.211, 1729.595, 1764.491, 1847.433, 2118.513, 2204.10, 2447.69 },
          { 0.013, 0.004, 0.002, 0.0021, 0.007, 0.007, 0.008, 0.006, 0.010, 0.012, 0.010, 0.015, 0.014, 0.017, 0.025, 0.04, 0.03 } },

        { "241Am (26.3, 59.5 keV)",
          { 26.3446, 59.5409 }, { 0.0002, 0.0001 } }
    };
}

void AutoCalibDialog::setupUI()
{
    const QFont dlgFont = Design::getDialogFont();
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(8);
    mainLayout->setContentsMargins(12, 12, 12, 12);

    // 1. Reference Energies Selection (INPUTRENE)
    QGroupBox *grpRef = new QGroupBox(tr("1. Reference Energies (INPUTRENE)"), this);
    QVBoxLayout *refLayout = new QVBoxLayout(grpRef);
    refLayout->setSpacing(6);

    QHBoxLayout *rowSource = new QHBoxLayout();
    m_radioSource = new QRadioButton(tr("Standard Source:"), grpRef);
    m_radioSource->setChecked(true);
    m_comboSources = new QComboBox(grpRef);
    for (const auto &iso : m_isotopes) {
        m_comboSources->addItem(iso.name);
    }
    rowSource->addWidget(m_radioSource);
    rowSource->addWidget(m_comboSources, 1);
    refLayout->addLayout(rowSource);

    QHBoxLayout *rowManual = new QHBoxLayout();
    m_radioManual = new QRadioButton(tr("Manual Energies:"), grpRef);
    m_editManualEnergies = new QLineEdit(grpRef);
    m_editManualEnergies->setPlaceholderText(tr("e.g. 1173.2, 1332.5 (comma or space separated)"));
    rowManual->addWidget(m_radioManual);
    rowManual->addWidget(m_editManualEnergies, 1);
    refLayout->addLayout(rowManual);

    QHBoxLayout *rowFile = new QHBoxLayout();
    m_radioFile = new QRadioButton(tr("From File:"), grpRef);
    m_editFilePath = new QLineEdit(grpRef);
    m_editFilePath->setPlaceholderText(tr("Select energy list file..."));
    QPushButton *btnBrowse = new QPushButton(tr("Browse..."), grpRef);
    btnBrowse->setFont(dlgFont);
    connect(btnBrowse, &QPushButton::clicked, this, &AutoCalibDialog::onBrowseFile);
    rowFile->addWidget(m_radioFile);
    rowFile->addWidget(m_editFilePath, 1);
    rowFile->addWidget(btnBrowse);
    refLayout->addLayout(rowFile);

    QButtonGroup *sourceGrp = new QButtonGroup(this);
    sourceGrp->addButton(m_radioSource);
    sourceGrp->addButton(m_radioManual);
    sourceGrp->addButton(m_radioFile);

    connect(m_radioSource, &QRadioButton::toggled, this, &AutoCalibDialog::onSourceTypeChanged);
    connect(m_radioManual, &QRadioButton::toggled, this, &AutoCalibDialog::onSourceTypeChanged);
    connect(m_radioFile, &QRadioButton::toggled, this, &AutoCalibDialog::onSourceTypeChanged);

    mainLayout->addWidget(grpRef);

    // 2. Gain & Search Constraints
    QGroupBox *grpConstraints = new QGroupBox(tr("2. Calibration Gain Window && Search Limits"), this);
    QGridLayout *constGrid = new QGridLayout(grpConstraints);
    constGrid->setSpacing(6);

    QLabel *lblMinSlope = new QLabel(tr("Min Slope (keV/ch):"), grpConstraints);
    m_spinMinSlope = new QDoubleSpinBox(grpConstraints);
    m_spinMinSlope->setRange(0.01, 10.0);
    m_spinMinSlope->setValue(0.20);
    m_spinMinSlope->setDecimals(3);

    QLabel *lblMaxSlope = new QLabel(tr("Max Slope (keV/ch):"), grpConstraints);
    m_spinMaxSlope = new QDoubleSpinBox(grpConstraints);
    m_spinMaxSlope->setRange(0.01, 20.0);
    m_spinMaxSlope->setValue(2.00);
    m_spinMaxSlope->setDecimals(3);

    QLabel *lblMaxOffset = new QLabel(tr("Max |Offset| (keV):"), grpConstraints);
    m_spinMaxOffset = new QDoubleSpinBox(grpConstraints);
    m_spinMaxOffset->setRange(0.0, 1000.0);
    m_spinMaxOffset->setValue(150.0);
    m_spinMaxOffset->setDecimals(1);

    QLabel *lblSigma = new QLabel(tr("Peak Sigma (ch):"), grpConstraints);
    m_spinSigma = new QDoubleSpinBox(grpConstraints);
    m_spinSigma->setRange(1.0, 50.0);   // ROOT TSpectrum::Search rejects sigma < 1
    m_spinSigma->setValue(2.5);
    m_spinSigma->setToolTip(tr("Expected peak standard deviation in channels (minimum 1.0 ch)"));

    QLabel *lblThresh = new QLabel(tr("Peak Threshold (%):"), grpConstraints);
    m_spinThreshold = new QDoubleSpinBox(grpConstraints);
    m_spinThreshold->setRange(0.1, 90.0);
    m_spinThreshold->setSingleStep(0.5);
    m_spinThreshold->setValue(5.0);
    m_spinThreshold->setDecimals(1);
    m_spinThreshold->setSuffix("%");

    constGrid->addWidget(lblMinSlope, 0, 0);
    constGrid->addWidget(m_spinMinSlope, 0, 1);
    constGrid->addWidget(lblMaxSlope, 0, 2);
    constGrid->addWidget(m_spinMaxSlope, 0, 3);
    constGrid->addWidget(lblMaxOffset, 0, 4);
    constGrid->addWidget(m_spinMaxOffset, 0, 5);

    constGrid->addWidget(lblSigma, 1, 0);
    constGrid->addWidget(m_spinSigma, 1, 1);
    constGrid->addWidget(lblThresh, 1, 2);
    constGrid->addWidget(m_spinThreshold, 1, 3);

    mainLayout->addWidget(grpConstraints);

    // 3. Peak Matches Preview Table
    QGroupBox *grpMatches = new QGroupBox(tr("3. Detected Peaks && Matched Reference Lines"), this);
    QVBoxLayout *matchesLayout = new QVBoxLayout(grpMatches);

    m_tableMatches = new QTableWidget(grpMatches);
    m_tableMatches->setColumnCount(5);
    m_tableMatches->setHorizontalHeaderLabels({tr("Peak #"), tr("Channel"), tr("Counts"), tr("Matched Energy (keV)"), tr("Residual (keV)")});
    m_tableMatches->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_tableMatches->verticalHeader()->setVisible(false);
    matchesLayout->addWidget(m_tableMatches);

    QHBoxLayout *actionLayout = new QHBoxLayout();
    QPushButton *btnSearch = new QPushButton(tr("Search && Match Peaks"), grpMatches);
    btnSearch->setFont(dlgFont);
    connect(btnSearch, &QPushButton::clicked, this, &AutoCalibDialog::runSearchAndMatch);

    m_lblResultStatus = new QLabel(tr("Ready to search peaks and match reference energies."), grpMatches);
    m_lblResultStatus->setFont(dlgFont);

    actionLayout->addWidget(btnSearch);
    actionLayout->addSpacing(10);
    actionLayout->addWidget(m_lblResultStatus, 1);
    matchesLayout->addLayout(actionLayout);

    mainLayout->addWidget(grpMatches);

    // Dialog bottom buttons
    QHBoxLayout *btnLayout = new QHBoxLayout();
    m_btnApply = new QPushButton(tr("Apply Calibration"), this);
    m_btnApply->setFont(dlgFont);
    m_btnApply->setEnabled(false);
    connect(m_btnApply, &QPushButton::clicked, this, &AutoCalibDialog::applyCalibration);

    QPushButton *btnClose = new QPushButton(tr("Close"), this);
    btnClose->setFont(dlgFont);
    connect(btnClose, &QPushButton::clicked, this, &QDialog::reject);

    btnLayout->addStretch(1);
    btnLayout->addWidget(m_btnApply);
    btnLayout->addWidget(btnClose);
    mainLayout->addLayout(btnLayout);

    onSourceTypeChanged();
}

void AutoCalibDialog::onSourceTypeChanged()
{
    m_comboSources->setEnabled(m_radioSource->isChecked());
    m_editManualEnergies->setEnabled(m_radioManual->isChecked());
    m_editFilePath->setEnabled(m_radioFile->isChecked());
}

void AutoCalibDialog::onBrowseFile()
{
    QString remotePath;
    bool isRemote = false;
    QString fileName = NuFileDialog::getOpenFileName(this, tr("Select Energy Reference File"), "",
        tr("Text Files (*.txt *.dat *.ener);;All Files (*)"), nullptr, &remotePath, &isRemote);
    if (!fileName.isEmpty()) {
        m_editFilePath->setText(fileName);
    }
}

std::vector<double> AutoCalibDialog::getSelectedReferenceEnergies() const
{
    std::vector<double> energies;

    if (m_radioSource->isChecked()) {
        const int idx = m_comboSources->currentIndex();
        if (idx >= 0 && idx < static_cast<int>(m_isotopes.size())) {
            energies = m_isotopes[idx].energies;
        }
    } else if (m_radioManual->isChecked()) {
        QString txt = m_editManualEnergies->text();
        QStringList parts = txt.split(QRegExp("[,;\\s]+"), Qt::SkipEmptyParts);
        for (const QString &p : parts) {
            bool ok = false;
            double v = p.toDouble(&ok);
            if (ok && v > 0.0) {
                energies.push_back(v);
            }
        }
    } else if (m_radioFile->isChecked()) {
        QFile file(m_editFilePath->text());
        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream in(&file);
            // One energy per line; the first number is used, so extra columns (uncertainty,
            // intensity, ...) are ignored. Lines starting with '#' or '!' are comments.
            static const QRegExp sep("[,;\\s]+");
            while (!in.atEnd()) {
                const QString line = in.readLine().trimmed();
                if (line.isEmpty() || line.startsWith('#') || line.startsWith('!')) continue;
                const QString first = line.section(sep, 0, 0, QString::SectionSkipEmpty);
                bool ok = false;
                const double v = first.toDouble(&ok);
                if (ok && v > 0.0) {
                    energies.push_back(v);
                }
            }
        }
    }

    std::sort(energies.begin(), energies.end());
    energies.erase(std::unique(energies.begin(), energies.end()), energies.end());
    return energies;
}

void AutoCalibDialog::runSearchAndMatch()
{
    if (!m_mainCanvas) return;
    TracknHistogram *hist = m_mainCanvas->getActiveTracknHistogram();
    if (!hist) {
        QMessageBox::warning(this, tr("Error"), tr("No active histogram found."));
        return;
    }

    std::vector<double> refEnergies = getSelectedReferenceEnergies();
    if (refEnergies.size() < 2) {
        QMessageBox::warning(this, tr("Reference Energies"),
            tr("At least 2 reference energies are required for calibration."));
        return;
    }

    const double sigma     = m_spinSigma->value();
    const double threshold = m_spinThreshold->value() / 100.0;

    // 1. Peak search matching Xtrackn peaksearch(0)
    std::vector<DetectedPeak> detected = findPeaksWithTSpectrum(hist, sigma, threshold, false);
    if (detected.size() < 2) {
        m_lblResultStatus->setText(tr("Insufficient peaks detected (< 2). Try lowering threshold or adjusting sigma."));
        m_btnApply->setEnabled(false);
        return;
    }

    // Sort detected peaks by channel
    std::sort(detected.begin(), detected.end(), [](const DetectedPeak &a, const DetectedPeak &b) {
        return a.channel < b.channel;
    });

    const double k1Min   = m_spinMinSlope->value();
    const double k1Max   = m_spinMaxSlope->value();
    const double k0Max   = m_spinMaxOffset->value();
    if (k1Min > k1Max) {
        m_lblResultStatus->setText(tr("Min Slope (%1 keV/ch) is larger than Max Slope (%2 keV/ch).")
            .arg(k1Min, 0, 'f', 3).arg(k1Max, 0, 'f', 3));
        m_btnApply->setEnabled(false);
        return;
    }

    const std::size_t nRene  = refEnergies.size();
    const std::size_t nPeaks = detected.size();

    std::vector<double> peakCh(nPeaks);
    for (std::size_t p = 0; p < nPeaks; ++p) peakCh[p] = detected[p].channel;

    // Channel tolerance for associating a reference line with a detected peak
    const double matchTol = std::max(3.0, sigma * 2.0);

    // Scores a trial calibration E = a0 + a1*ch. Every (reference, peak) pair within matchTol is
    // collected (peaks located by binary search on the sorted channels), then pairs are assigned
    // 1-to-1 closest-first, so a weak line can never claim a peak that sits closer to another line.
    struct TrialScore {
        int nFound = 0;
        double sumHeight = 0.0;
        double sumSqChErr = 0.0;
        std::vector<std::pair<int, int>> matches; // <peakIdx, reneIdx>
    };
    std::vector<std::tuple<double, int, int>> candPairs; // <|diff|, reneIdx, peakIdx>
    std::vector<char> peakUsed(nPeaks), refUsed(nRene);
    auto scoreTrial = [&](double a0, double a1, TrialScore &out) {
        candPairs.clear();
        for (std::size_t r = 0; r < nRene; ++r) {
            const double expCh = (refEnergies[r] - a0) / a1;
            auto it = std::lower_bound(peakCh.begin(), peakCh.end(), expCh - matchTol);
            for (; it != peakCh.end() && *it <= expCh + matchTol; ++it) {
                candPairs.emplace_back(std::abs(*it - expCh), static_cast<int>(r),
                                       static_cast<int>(it - peakCh.begin()));
            }
        }
        std::sort(candPairs.begin(), candPairs.end());
        std::fill(peakUsed.begin(), peakUsed.end(), 0);
        std::fill(refUsed.begin(), refUsed.end(), 0);
        out.nFound = 0;
        out.sumHeight = 0.0;
        out.sumSqChErr = 0.0;
        out.matches.clear();
        for (const auto &cp : candPairs) {
            const double diff = std::get<0>(cp);
            const int r = std::get<1>(cp);
            const int p = std::get<2>(cp);
            if (refUsed[r] || peakUsed[p]) continue;
            refUsed[r] = 1;
            peakUsed[p] = 1;
            out.nFound++;
            out.sumHeight += detected[p].height;
            out.sumSqChErr += diff * diff;
            out.matches.push_back({p, r});
        }
    };

    // 2. Combinatorial point matching: every pair of reference lines (i1 < i2) is anchored on
    //    every pair of peaks (j1 < j2) whose spacing yields a slope inside [k1Min, k1Max].
    //    The admissible j2 range is found by binary search, so impossible pairs are never scored.
    int maxFound = 0;
    double bestA0 = 0.0;
    double bestA1 = 1.0;
    double bestSumHeight = -1.0;
    double bestRmsCh = 1e18;
    std::vector<std::pair<int, int>> bestMatches; // <peakIdx, reneIdx>
    TrialScore trial;

    for (std::size_t i1 = 0; i1 + 1 < nRene; ++i1) {
        for (std::size_t i2 = i1 + 1; i2 < nRene; ++i2) {
            const double dE = refEnergies[i2] - refEnergies[i1];
            if (dE <= 0.0) continue;
            for (std::size_t j1 = 0; j1 + 1 < nPeaks; ++j1) {
                const double ch1 = peakCh[j1];
                auto lo = std::lower_bound(peakCh.begin() + j1 + 1, peakCh.end(), ch1 + dE / k1Max);
                auto hi = std::upper_bound(lo, peakCh.end(), ch1 + dE / k1Min);
                for (auto it = lo; it != hi; ++it) {
                    const double dCh = *it - ch1;
                    if (dCh <= 0.0) continue;

                    const double a1 = dE / dCh;
                    if (a1 < k1Min || a1 > k1Max) continue;

                    const double a0 = refEnergies[i1] - a1 * ch1;
                    if (std::abs(a0) > k0Max) continue;

                    scoreTrial(a0, a1, trial);
                    if (trial.nFound < 2) continue;

                    const double rmsCh = std::sqrt(trial.sumSqChErr / static_cast<double>(trial.nFound));
                    bool isBetter = (trial.nFound > maxFound);
                    if (!isBetter && trial.nFound == maxFound) {
                        if (trial.nFound == 2) {
                            isBetter = (trial.sumHeight > bestSumHeight);
                        } else {
                            isBetter = (rmsCh < bestRmsCh - 1e-6) ||
                                       (std::abs(rmsCh - bestRmsCh) <= 1e-6 && trial.sumHeight > bestSumHeight);
                        }
                    }

                    if (isBetter) {
                        maxFound = trial.nFound;
                        bestA0 = a0;
                        bestA1 = a1;
                        bestSumHeight = trial.sumHeight;
                        bestRmsCh = rmsCh;
                        bestMatches = trial.matches;
                    }
                }
            }
        }
    }

    if (maxFound < 2) {
        m_lblResultStatus->setText(tr("No consistent calibration pattern found within gain limits."));
        m_btnApply->setEnabled(false);
        return;
    }

    // 3. Least-squares linear regression over matched pairs (matching Curfit lines 7856-7864)
    double sumX = 0, sumY = 0, sumXX = 0, sumXY = 0;
    const int N = static_cast<int>(bestMatches.size());
    for (const auto &match : bestMatches) {
        const double x = detected[match.first].channel;
        const double y = refEnergies[match.second];
        sumX += x;
        sumY += y;
        sumXX += x * x;
        sumXY += x * y;
    }
    const double delta = N * sumXX - sumX * sumX;
    if (std::abs(delta) > 1e-12) {
        bestA0 = (sumXX * sumY - sumX * sumXY) / delta;
        bestA1 = (N * sumXY - sumX * sumY) / delta;
    }

    m_bestA0 = bestA0;
    m_bestA1 = bestA1;
    m_bestA2 = 0.0;
    m_matchedCount = maxFound;

    // 4. Populate preview table with theme-aware colors
    const bool isDarkDlg = Design::getDialogBackgroundColor().lightness() < 128;
    const QColor matchCol(isDarkDlg ? "#4ade80" : "#15803d");
    const QColor resCol = Design::getDialogAccentColor();

    m_tableMatches->setRowCount(static_cast<int>(detected.size()));
    for (int i = 0; i < static_cast<int>(detected.size()); ++i) {
        m_tableMatches->setItem(i, 0, new QTableWidgetItem(QString("#%1").arg(i + 1)));
        m_tableMatches->setItem(i, 1, new QTableWidgetItem(QString::number(detected[i].channel, 'f', 2)));
        m_tableMatches->setItem(i, 2, new QTableWidgetItem(QString::number(detected[i].height, 'f', 0)));

        auto it = std::find_if(bestMatches.begin(), bestMatches.end(), [i](const std::pair<int, int> &m) {
            return m.first == i;
        });

        if (it != bestMatches.end()) {
            const double refE = refEnergies[it->second];
            const double fitE = bestA0 + bestA1 * detected[i].channel;
            const double res  = fitE - refE;
            QTableWidgetItem *itemE = new QTableWidgetItem(QString::number(refE, 'f', 2));
            itemE->setForeground(QBrush(matchCol));
            m_tableMatches->setItem(i, 3, itemE);

            QTableWidgetItem *itemRes = new QTableWidgetItem(QString("%1%2").arg(res >= 0 ? "+" : "").arg(res, 0, 'f', 2));
            itemRes->setForeground(QBrush(resCol));
            m_tableMatches->setItem(i, 4, itemRes);
        } else {
            m_tableMatches->setItem(i, 3, new QTableWidgetItem("-"));
            m_tableMatches->setItem(i, 4, new QTableWidgetItem("-"));
        }
    }

    m_lblResultStatus->setText(QString("Fit: E = %1 + %2 * Ch (matched %3 of %4 lines)")
        .arg(bestA0, 0, 'f', 2)
        .arg(bestA1, 0, 'f', 4)
        .arg(maxFound)
        .arg(refEnergies.size()));
    m_btnApply->setEnabled(true);
}

void AutoCalibDialog::applyCalibration()
{
    if (!m_mainCanvas) return;
    TracknHistogram *hist = m_mainCanvas->getActiveTracknHistogram();
    if (!hist) return;

    hist->SetCalibration(m_bestA0, m_bestA1, m_bestA2);

    const int sel_i = m_mainCanvas->SelectedElement_i;
    const int sel_j = m_mainCanvas->SelectedElement_j;

    m_mainCanvas->renderPeakLabels(sel_i, sel_j);
    m_mainCanvas->renderPeakSearchLabels(sel_i, sel_j);
    m_mainCanvas->updateAxisStatusLabels();

    if (m_mainCanvas->getRootCanvas() && m_mainCanvas->getRootCanvas()->getCanvas()) {
        m_mainCanvas->getRootCanvas()->getCanvas()->Modified();
        m_mainCanvas->getRootCanvas()->getCanvas()->Update();
    }

    CommandPrompt::logInfo("Calibration",
        QString("Auto-Calibration applied (AK): A(0)=%1, A(1)=%2 (%3 peaks matched)")
            .arg(m_bestA0, 0, 'f', 4)
            .arg(m_bestA1, 0, 'f', 6)
            .arg(m_matchedCount));

    accept();
}
