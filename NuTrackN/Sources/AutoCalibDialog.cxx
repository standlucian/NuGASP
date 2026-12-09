#include "AutoCalibDialog.h"
#include "canvas.h"
#include "PeakFit.h"
#include "tracknhistogram.h"
#include "Design.h"
#include "CalibSources.h"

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
#include <QSettings>
#include <QFileInfo>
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
    loadReferenceSettings();
}

//==============================================================================
// loadReferenceSettings / saveReferenceSettings
//==============================================================================
// The reference-energy inputs (chosen standard source, manual energy list, energy
// file, and which of the three is selected) persist across dialog openings and
// application restarts. They are saved whenever a search is run.
//==============================================================================
void AutoCalibDialog::loadReferenceSettings()
{
    QSettings settings("NuGASP", "NuTrackN");
    settings.beginGroup("AutoCalib");

    const QString sourceName = settings.value("sourceName").toString();
    for (int i = 0; i < static_cast<int>(m_isotopes.size()); ++i) {
        if (m_isotopes[i].sourceName == sourceName) {
            m_comboSources->setCurrentIndex(i);
            break;
        }
    }
    m_editManualEnergies->setText(settings.value("manualEnergies").toString());
    m_editFilePath->setText(settings.value("energyFile").toString());

    const QString mode = settings.value("mode", "source").toString();
    if (mode == "manual") {
        m_radioManual->setChecked(true);
    } else if (mode == "file") {
        m_radioFile->setChecked(true);
    } else {
        m_radioSource->setChecked(true);
    }
    settings.endGroup();
    onSourceTypeChanged();
}

void AutoCalibDialog::saveReferenceSettings() const
{
    QSettings settings("NuGASP", "NuTrackN");
    settings.beginGroup("AutoCalib");
    const int idx = m_comboSources->currentIndex();
    if (idx >= 0 && idx < static_cast<int>(m_isotopes.size())) {
        settings.setValue("sourceName", m_isotopes[idx].sourceName);
    }
    settings.setValue("manualEnergies", m_editManualEnergies->text());
    settings.setValue("energyFile", m_editFilePath->text());
    settings.setValue("mode", m_radioManual->isChecked() ? "manual"
                            : m_radioFile->isChecked() ? "file" : "source");
    settings.endGroup();
}

void AutoCalibDialog::initIsotopes()
{
    // Standard sources from the shared catalog (CalibSources.h). Single-line sources
    // (137Cs) are skipped: pattern matching needs at least two lines.
    m_isotopes.clear();
    for (const CalibSource &src : calibSourceCatalog()) {
        if (src.lines.size() < 2) continue;
        StandardIsotope iso;
        iso.sourceName = src.name;
        iso.name = src.label;
        for (const CalibLine &l : src.lines) {
            iso.energies.push_back(l.energy);
            iso.errors.push_back(l.uncertainty);
        }
        m_isotopes.push_back(iso);
    }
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

    m_btnRefine = new QPushButton(tr("Refine in DT..."), this);
    m_btnRefine->setFont(dlgFont);
    m_btnRefine->setEnabled(false);
    m_btnRefine->setToolTip(tr("Open AutoTrace / TrackFit (DT) seeded with this calibration to refine it "
                               "with fitted peak centroids and higher polynomial orders"));
    connect(m_btnRefine, &QPushButton::clicked, this, &AutoCalibDialog::requestRefineInDT);

    QPushButton *btnClose = new QPushButton(tr("Close"), this);
    btnClose->setFont(dlgFont);
    connect(btnClose, &QPushButton::clicked, this, &QDialog::reject);

    btnLayout->addStretch(1);
    btnLayout->addWidget(m_btnRefine);
    btnLayout->addWidget(m_btnApply);
    btnLayout->addWidget(btnClose);
    mainLayout->addLayout(btnLayout);

    onSourceTypeChanged();

    // Any change of input makes the previewed result stale
    connect(m_radioSource, &QRadioButton::toggled, this, &AutoCalibDialog::invalidateResult);
    connect(m_radioManual, &QRadioButton::toggled, this, &AutoCalibDialog::invalidateResult);
    connect(m_comboSources, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &AutoCalibDialog::invalidateResult);
    connect(m_editManualEnergies, &QLineEdit::textChanged, this, &AutoCalibDialog::invalidateResult);
    connect(m_editFilePath, &QLineEdit::textChanged, this, &AutoCalibDialog::invalidateResult);
    for (QDoubleSpinBox *spin : {m_spinMinSlope, m_spinMaxSlope, m_spinMaxOffset, m_spinSigma, m_spinThreshold}) {
        connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &AutoCalibDialog::invalidateResult);
    }
}

void AutoCalibDialog::invalidateResult()
{
    if (!m_btnApply->isEnabled() && !m_btnRefine->isEnabled()) return;
    m_btnApply->setEnabled(false);
    m_btnRefine->setEnabled(false);
    m_lblResultStatus->setStyleSheet(QString());
    m_lblResultStatus->setText(tr("Settings changed: click Search & Match Peaks again."));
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
    const QString startDir = m_editFilePath->text().isEmpty()
        ? QString() : QFileInfo(m_editFilePath->text()).absolutePath();
    QString fileName = NuFileDialog::getOpenFileName(this, tr("Select Energy Reference File"), startDir,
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

//==============================================================================
// matchPeaks (static)
//==============================================================================
// Legacy autoECALIBRATION: TSpectrum peak search, then every pair of reference
// lines is anchored on every pair of peaks whose spacing gives a slope inside
// [minSlope, maxSlope]; the trial matching the most lines wins, and a linear
// least-squares fit over its matched pairs gives the calibration.
//==============================================================================
bool AutoCalibDialog::matchPeaks(TracknHistogram *hist, const AutoCalibParams &params, AutoCalibMatch &out)
{
    out = AutoCalibMatch();
    if (!hist) {
        out.error = tr("No active histogram found.");
        return false;
    }
    const std::vector<double> &refEnergies = params.energies;
    if (refEnergies.size() < 2) {
        out.error = tr("At least 2 reference energies are required for calibration.");
        return false;
    }
    const double k1Min = params.minSlope;
    const double k1Max = params.maxSlope;
    const double k0Max = params.maxOffset;
    if (k1Min > k1Max) {
        out.error = tr("Min Slope (%1 keV/ch) is larger than Max Slope (%2 keV/ch).")
            .arg(k1Min, 0, 'f', 3).arg(k1Max, 0, 'f', 3);
        return false;
    }

    const double sigma = std::max(1.0, params.peakSigma);   // TSpectrum::Search rejects sigma < 1

    // 1. Peak search matching Xtrackn peaksearch(0)
    std::vector<DetectedPeak> detected = findPeaksWithTSpectrum(hist, sigma, params.peakThreshold, false);
    if (detected.size() < 2) {
        out.error = tr("Insufficient peaks detected (< 2). Try lowering threshold or adjusting sigma.");
        return false;
    }
    std::sort(detected.begin(), detected.end(), [](const DetectedPeak &a, const DetectedPeak &b) {
        return a.channel < b.channel;
    });

    const std::size_t nRene  = refEnergies.size();
    const std::size_t nPeaks = detected.size();

    std::vector<double> peakCh(nPeaks);
    for (std::size_t p = 0; p < nPeaks; ++p) peakCh[p] = detected[p].channel;

    // Channel tolerance for associating a reference line with a detected peak
    const double matchTol = std::max(3.0, sigma * 2.0);
    out.matchTolCh = matchTol;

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
    auto scoreTrial = [&](double a0, double a1, TrialScore &res) {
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
        res.nFound = 0;
        res.sumHeight = 0.0;
        res.sumSqChErr = 0.0;
        res.matches.clear();
        for (const auto &cp : candPairs) {
            const double diff = std::get<0>(cp);
            const int r = std::get<1>(cp);
            const int p = std::get<2>(cp);
            if (refUsed[r] || peakUsed[p]) continue;
            refUsed[r] = 1;
            peakUsed[p] = 1;
            res.nFound++;
            res.sumHeight += detected[p].height;
            res.sumSqChErr += diff * diff;
            res.matches.push_back({p, r});
        }
    };

    // 2. Combinatorial point matching: every pair of reference lines (i1 < i2) is anchored on
    //    every pair of peaks (j1 < j2) whose spacing yields a slope inside [k1Min, k1Max].
    //    The admissible j2 range is found by binary search, so impossible pairs are never scored.
    //    The search runs twice: first for the best trial, then for the best trial that is
    //    clearly different from it (its runner-up), which measures how unambiguous the match is.
    struct Best {
        int maxFound = 0;
        double a0 = 0.0;
        double a1 = 1.0;
        double sumHeight = -1.0;
        double rmsCh = 1e18;
        std::vector<std::pair<int, int>> matches; // <peakIdx, reneIdx>
    };
    // A trial is a different calibration from the winner when it shares at most one
    // (peak, line) pair with it: two shared pairs already fix the same straight line.
    auto sharesTwoPairs = [](const std::vector<std::pair<int, int>> &a,
                             const std::vector<std::pair<int, int>> &b) {
        int shared = 0;
        for (const auto &x : a) {
            if (std::find(b.begin(), b.end(), x) != b.end() && ++shared >= 2) return true;
        }
        return false;
    };
    TrialScore trial;
    auto search = [&](const Best *exclude) {
        Best best;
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
                        if (exclude && sharesTwoPairs(trial.matches, exclude->matches)) continue;

                        const double rmsCh = std::sqrt(trial.sumSqChErr / static_cast<double>(trial.nFound));
                        bool isBetter = (trial.nFound > best.maxFound);
                        if (!isBetter && trial.nFound == best.maxFound) {
                            if (trial.nFound == 2) {
                                isBetter = (trial.sumHeight > best.sumHeight);
                            } else {
                                isBetter = (rmsCh < best.rmsCh - 1e-6) ||
                                           (std::abs(rmsCh - best.rmsCh) <= 1e-6 && trial.sumHeight > best.sumHeight);
                            }
                        }

                        if (isBetter) {
                            best.maxFound = trial.nFound;
                            best.a0 = a0;
                            best.a1 = a1;
                            best.sumHeight = trial.sumHeight;
                            best.rmsCh = rmsCh;
                            best.matches = trial.matches;
                        }
                    }
                }
            }
        }
        return best;
    };

    const Best winner = search(nullptr);
    const int maxFound = winner.maxFound;
    double bestA0 = winner.a0;
    double bestA1 = winner.a1;
    const std::vector<std::pair<int, int>> &bestMatches = winner.matches;

    out.peakChannels = peakCh;
    out.peakHeights.resize(nPeaks);
    for (std::size_t p = 0; p < nPeaks; ++p) out.peakHeights[p] = detected[p].height;

    if (maxFound < 2) {
        out.error = tr("No consistent calibration pattern found within gain limits.");
        return false;
    }

    const Best runnerUp = search(&winner);
    out.runnerUpMatched = runnerUp.maxFound;
    out.runnerUpA0 = runnerUp.a0;
    out.runnerUpA1 = runnerUp.a1;

    // 3. Least-squares linear regression over matched pairs (matching Curfit lines 7856-7864)
    double sumX = 0, sumY = 0, sumXX = 0, sumXY = 0;
    const int N = static_cast<int>(bestMatches.size());
    for (const auto &match : bestMatches) {
        const double x = peakCh[match.first];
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

    out.a0 = bestA0;
    out.a1 = bestA1;
    out.matched = maxFound;
    out.matches = bestMatches;

    // Quality: scatter of the matched peaks about the final line, and how many reference
    // lines the spectrum can contain at all under this calibration.
    double sumSq = 0.0;
    for (const auto &match : bestMatches) {
        const double r = peakCh[match.first] - (refEnergies[match.second] - bestA0) / bestA1;
        sumSq += r * r;
    }
    out.rmsCh = std::sqrt(sumSq / static_cast<double>(N));
    const double chMax = hist->GetXaxis()->GetXmax();
    const double chMin = hist->GetXaxis()->GetXmin();
    for (double e : refEnergies) {
        const double c = (e - bestA0) / bestA1;
        if (c >= chMin && c <= chMax) out.linesInRange++;
    }
    return true;
}

//==============================================================================
// storeSessionState
//==============================================================================
// Records the reference list and search settings for AT (see CalibSources.h).
// A standard source keeps its catalog uncertainties and primary-line flags.
//==============================================================================
void AutoCalibDialog::storeSessionState(const std::vector<double> &energies) const
{
    CalibSession &session = calibSession();
    session.lines.clear();
    session.sourceName.clear();

    const int idx = m_comboSources->currentIndex();
    if (m_radioSource->isChecked() && idx >= 0 && idx < static_cast<int>(m_isotopes.size())) {
        const int catIdx = findCalibSource(m_isotopes[idx].sourceName);
        if (catIdx >= 0) {
            session.sourceName = m_isotopes[idx].sourceName;
            for (const CalibLine &l : calibSourceCatalog()[catIdx].lines) {
                session.lines.push_back({l.energy, l.uncertainty, l.primary});
            }
        }
    }
    if (session.lines.empty()) {
        for (double e : energies) session.lines.push_back({e, 0.0, true});
    }

    session.minSlope      = m_spinMinSlope->value();
    session.maxSlope      = m_spinMaxSlope->value();
    session.maxOffset     = m_spinMaxOffset->value();
    session.peakSigma     = m_spinSigma->value();
    session.peakThreshold = m_spinThreshold->value() / 100.0;
}

void AutoCalibDialog::runSearchAndMatch()
{
    if (!m_mainCanvas) return;
    TracknHistogram *hist = m_mainCanvas->getActiveTracknHistogram();
    if (!hist) {
        QMessageBox::warning(this, tr("Error"), tr("No active histogram found."));
        return;
    }

    saveReferenceSettings();

    AutoCalibParams params;
    params.energies      = getSelectedReferenceEnergies();
    params.minSlope      = m_spinMinSlope->value();
    params.maxSlope      = m_spinMaxSlope->value();
    params.maxOffset     = m_spinMaxOffset->value();
    params.peakSigma     = m_spinSigma->value();
    params.peakThreshold = m_spinThreshold->value() / 100.0;

    if (params.energies.size() < 2) {
        if (m_radioFile->isChecked() && !QFile(m_editFilePath->text()).open(QIODevice::ReadOnly)) {
            QMessageBox::warning(this, tr("Reference Energies"),
                tr("Cannot read the energy file:\n%1").arg(m_editFilePath->text()));
            return;
        }
        QMessageBox::warning(this, tr("Reference Energies"),
            tr("At least 2 reference energies are required for calibration."));
        return;
    }
    storeSessionState(params.energies);

    AutoCalibMatch match;
    const bool ok = matchPeaks(hist, params, match);
    m_lblResultStatus->setStyleSheet(QString());
    if (!ok) {
        m_lblResultStatus->setText(match.error);
        m_btnApply->setEnabled(false);
        m_btnRefine->setEnabled(false);
        if (match.peakChannels.empty()) return;
    } else {
        m_bestA0 = match.a0;
        m_bestA1 = match.a1;
        m_bestA2 = 0.0;
        m_matchedCount = match.matched;
        m_matchEnergies = params.energies;
        m_matchSourceName.clear();
        const int idx = m_comboSources->currentIndex();
        if (m_radioSource->isChecked() && idx >= 0 && idx < static_cast<int>(m_isotopes.size())) {
            m_matchSourceName = m_isotopes[idx].sourceName;
        }
    }

    // 4. Populate preview table with theme-aware colors
    const bool isDarkDlg = Design::getDialogBackgroundColor().lightness() < 128;
    const QColor matchCol(isDarkDlg ? "#4ade80" : "#15803d");
    const QColor resCol = Design::getDialogAccentColor();

    const int nPeaks = static_cast<int>(match.peakChannels.size());
    m_tableMatches->setRowCount(nPeaks);
    for (int i = 0; i < nPeaks; ++i) {
        m_tableMatches->setItem(i, 0, new QTableWidgetItem(QString("#%1").arg(i + 1)));
        m_tableMatches->setItem(i, 1, new QTableWidgetItem(QString::number(match.peakChannels[i], 'f', 2)));
        m_tableMatches->setItem(i, 2, new QTableWidgetItem(QString::number(match.peakHeights[i], 'f', 0)));

        auto it = std::find_if(match.matches.begin(), match.matches.end(), [i](const std::pair<int, int> &m) {
            return m.first == i;
        });

        if (ok && it != match.matches.end()) {
            const double refE = params.energies[it->second];
            const double fitE = match.a0 + match.a1 * match.peakChannels[i];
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
    if (!ok) return;

    // Result line plus a confidence verdict (see AutoCalibMatch::isUnambiguous)
    QString text = tr("Fit: E = %1 + %2 * Ch (matched %3 of %4 lines in range, RMS %5 ch)")
        .arg(match.a0, 0, 'f', 2)
        .arg(match.a1, 0, 'f', 4)
        .arg(match.matched)
        .arg(match.linesInRange)
        .arg(match.rmsCh, 0, 'f', 2);
    const bool isDark = Design::getDialogBackgroundColor().lightness() < 128;
    const QString warnColor = isDark ? "#f0c674" : "#b45309";
    if (!match.isVerifiable()) {
        text += tr("\nOnly 2 lines matched: any two peaks fit a line, so this cannot be cross-checked. "
                   "Verify the result before using it.");
        m_lblResultStatus->setStyleSheet(QString("color: %1;").arg(warnColor));
    } else if (!match.isUnambiguous()) {
        text += tr("\nAmbiguous: a different calibration (E = %1 + %2 * Ch) matches %3 lines. "
                   "Check the source and the slope / offset limits.")
            .arg(match.runnerUpA0, 0, 'f', 2).arg(match.runnerUpA1, 0, 'f', 4).arg(match.runnerUpMatched);
        m_lblResultStatus->setStyleSheet(QString("color: %1;").arg(warnColor));
    } else {
        text += tr("\nUnambiguous: the best different calibration matches only %1 lines.")
            .arg(match.runnerUpMatched);
    }
    m_lblResultStatus->setWordWrap(true);
    m_lblResultStatus->setText(text);
    m_btnApply->setEnabled(true);
    m_btnRefine->setEnabled(true);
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

void AutoCalibDialog::requestRefineInDT()
{
    // Hand over the inputs the shown calibration was computed from
    m_refineRequested = true;
    m_refineSourceName = m_matchSourceName;
    m_refineEnergies = m_matchEnergies;
    accept();
}
