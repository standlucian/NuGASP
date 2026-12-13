#include "EfficiencyDialog.h"
#include "canvas.h"
#include "Design.h"
#include "NuFileDialog.h"
#include "SpectrumImportDialog.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QDoubleSpinBox>
#include <QDoubleValidator>
#include <QRadioButton>
#include <QButtonGroup>
#include <QLineEdit>
#include <QLocale>
#include <QPushButton>
#include <QMessageBox>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QRegularExpression>
#include <cmath>

//==============================================================================
// Shared efficiency model (legacy Xtrackn effcor.F: eff_define / effvalue)
//==============================================================================
bool evaluateEfficiency(const EfficiencyConfig &cfg, double energyKeV, double &outEff)
{
    outEff = 1.0;
    double eff = 0.0;
    if (cfg.type == EfficiencyType::Polynomial) {
        if (cfg.coeffs.empty() || energyKeV < 1e-5) return false;
        // Horner in ln E, as effvalue()
        const double lnE = std::log(energyKeV);
        double y = 0.0;
        for (auto it = cfg.coeffs.rbegin(); it != cfg.coeffs.rend(); ++it) y = y * lnE + *it;
        eff = std::exp(y);
    } else if (cfg.type == EfficiencyType::Spectrum) {
        const long idx = std::lround(energyKeV);   // 1 keV/ch, as effvalue()
        if (idx < 0 || idx >= static_cast<long>(cfg.spectrumData.size())) return false;
        eff = cfg.spectrumData[static_cast<size_t>(idx)];
    } else {
        return false;
    }
    eff *= cfg.scalingFactor;
    if (!(eff > 0.0) || !std::isfinite(eff)) return false;
    outEff = eff;
    return true;
}

bool efficiencyCorrectionActive()
{
    const EfficiencyConfig &cfg = efficiencyConfig();
    if (cfg.type == EfficiencyType::Polynomial) return !cfg.coeffs.empty();
    if (cfg.type == EfficiencyType::Spectrum) return !cfg.spectrumData.empty();
    return false;
}

QString efficiencyCorrectedAreaText(double area, double areaErr, double energyKeV)
{
    double eff = 1.0;
    if (!std::isfinite(area) || !evaluateEfficiency(efficiencyConfig(), energyKeV, eff)) return QStringLiteral("-");
    const double corr = area / eff;
    const double corrErr = std::isfinite(areaErr) ? areaErr / eff : 0.0;
    if (std::abs(corr) < 9.9e7) {
        return QString("%1(%2)").arg(corr, 0, 'f', 0).arg(qRound64(corrErr));
    }
    return QString("%1(%2)").arg(corr, 0, 'e', 5).arg(corrErr, 0, 'e', 2);
}

bool loadEfficiencySpectrum(const QString &path, std::vector<double> &outData, QString &outError)
{
    outData.clear();
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        outError = QString("File not found: %1").arg(path);
        return false;
    }
    const SpectrumDetectionResult det = AutoDetectSpectrumFile(path.toStdString());
    QString err, warn;
    if (!ReadSpectrumData(path.toStdString(), det.guessedFormat, det.guessedLength, 0, outData, &err, &warn) || outData.empty()) {
        outError = err.isEmpty() ? QString("Could not read %1").arg(path) : err;
        outData.clear();
        return false;
    }
    if (!warn.isEmpty()) CommandPrompt::logWarning("Efficiency", warn);
    bool anyPositive = false;
    for (size_t k = 0; k < outData.size(); ++k) {
        if (outData[k] < 0.0 || !std::isfinite(outData[k])) {
            outError = QString("Invalid efficiency value %1 at channel %2 (%2 keV).").arg(outData[k]).arg(k);
            outData.clear();
            return false;
        }
        if (outData[k] > 1e-9) anyPositive = true;
    }
    if (!anyPositive) {
        outError = "The file holds no positive efficiency values.";
        outData.clear();
        return false;
    }
    return true;
}

//==============================================================================
// EfficiencyDialog
//==============================================================================
static QString spectrumStatusText(const std::vector<double> &data)
{
    int zeros = 0;
    for (double v : data) if (v <= 1e-9) ++zeros;
    QString text = QObject::tr("Loaded: %1 channels (0 - %2 keV).").arg(data.size()).arg(data.size() - 1);
    if (zeros > 0) {
        text += QObject::tr(" %1 channels hold no efficiency; areas at those energies are not corrected.").arg(zeros);
    }
    return text;
}

EfficiencyDialog::EfficiencyDialog(QMainCanvas *mainCanvas, QWidget *parent)
    : QDialog(parent), m_mainCanvas(mainCanvas)
{
    setWindowTitle(tr("Detector Efficiency Correction (DE)"));
    resize(560, 560);
    setFont(Design::getDialogFont());
    setStyleSheet(Design::getDialogStyleSheet());

    setupUI();
    loadCurrentConfig();
}

void EfficiencyDialog::setupUI()
{
    const QFont dlgFont = Design::getDialogFont();
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(10);
    mainLayout->setContentsMargins(14, 14, 14, 14);

    QLabel *intro = new QLabel(tr("Peak areas from integration and fits are divided by the full-energy-peak "
                                  "efficiency at the peak energy and reported in an extra Area/Eff column "
                                  "(calibrated spectra only)."), this);
    intro->setWordWrap(true);
    mainLayout->addWidget(intro);

    // 1. Correction mode (Xtrackn effcor.F: NONE / FUNCTION / SPECTRUM)
    QGroupBox *grpMode = new QGroupBox(tr("Efficiency Correction Mode"), this);
    QHBoxLayout *modeLayout = new QHBoxLayout(grpMode);
    m_radioNone = new QRadioButton(tr("None (No Correction)"), grpMode);
    m_radioPoly = new QRadioButton(tr("Polynomial: ln(Eff) = f(ln E)"), grpMode);
    m_radioSpec = new QRadioButton(tr("Efficiency Spectrum File"), grpMode);

    QButtonGroup *modeGroup = new QButtonGroup(this);
    modeGroup->addButton(m_radioNone);
    modeGroup->addButton(m_radioPoly);
    modeGroup->addButton(m_radioSpec);

    modeLayout->addWidget(m_radioNone);
    modeLayout->addWidget(m_radioPoly);
    modeLayout->addWidget(m_radioSpec);
    mainLayout->addWidget(grpMode);

    connect(m_radioNone, &QRadioButton::toggled, this, &EfficiencyDialog::onTypeChanged);
    connect(m_radioPoly, &QRadioButton::toggled, this, &EfficiencyDialog::onTypeChanged);
    connect(m_radioSpec, &QRadioButton::toggled, this, &EfficiencyDialog::onTypeChanged);

    // 2. Polynomial coefficients (full precision: small high-order terms matter)
    m_grpPoly = new QGroupBox(tr("Polynomial Coefficients: ln(Eff) = sum( A[i] * (ln E)^i ), E in keV"), this);
    QVBoxLayout *polyLayout = new QVBoxLayout(m_grpPoly);
    polyLayout->setSpacing(6);

    QGridLayout *coeffGrid = new QGridLayout();
    coeffGrid->setSpacing(6);
    m_editCoeffs.resize(6);
    for (int i = 0; i < 6; ++i) {
        QLabel *lbl = new QLabel(QString("A[%1]:").arg(i), m_grpPoly);
        QLineEdit *edit = new QLineEdit(m_grpPoly);
        auto *validator = new QDoubleValidator(edit);
        validator->setLocale(QLocale::c());
        validator->setNotation(QDoubleValidator::ScientificNotation);
        edit->setValidator(validator);
        edit->setText("0");
        coeffGrid->addWidget(lbl, i / 2, (i % 2) * 2);
        coeffGrid->addWidget(edit, i / 2, (i % 2) * 2 + 1);
        m_editCoeffs[i] = edit;
        connect(edit, &QLineEdit::textChanged, this, &EfficiencyDialog::updateTestCalculation);
    }
    polyLayout->addLayout(coeffGrid);

    QHBoxLayout *polyBtnLayout = new QHBoxLayout();
    QPushButton *btnLoadEff = new QPushButton(tr("Load from .eff..."), m_grpPoly);
    btnLoadEff->setFont(dlgFont);
    QPushButton *btnSaveEff = new QPushButton(tr("Save to .eff..."), m_grpPoly);
    btnSaveEff->setFont(dlgFont);
    connect(btnLoadEff, &QPushButton::clicked, this, &EfficiencyDialog::onLoadFile);
    connect(btnSaveEff, &QPushButton::clicked, this, &EfficiencyDialog::onSaveFile);
    polyBtnLayout->addWidget(btnLoadEff);
    polyBtnLayout->addWidget(btnSaveEff);
    polyBtnLayout->addStretch(1);
    polyLayout->addLayout(polyBtnLayout);
    mainLayout->addWidget(m_grpPoly);

    // 3. Efficiency spectrum (1 keV/ch)
    m_grpSpec = new QGroupBox(tr("Efficiency Spectrum (1 keV/ch: channel k holds the efficiency at k keV)"), this);
    QVBoxLayout *specOuter = new QVBoxLayout(m_grpSpec);
    QHBoxLayout *specLayout = new QHBoxLayout();
    m_editSpecPath = new QLineEdit(m_grpSpec);
    m_editSpecPath->setPlaceholderText(tr("Path to efficiency spectrum (.spe, .txt)..."));
    QPushButton *btnBrowse = new QPushButton(tr("Browse..."), m_grpSpec);
    btnBrowse->setFont(dlgFont);
    connect(btnBrowse, &QPushButton::clicked, this, &EfficiencyDialog::onBrowseSpectrum);
    connect(m_editSpecPath, &QLineEdit::editingFinished, this, &EfficiencyDialog::onSpectrumPathEdited);
    specLayout->addWidget(m_editSpecPath);
    specLayout->addWidget(btnBrowse);
    specOuter->addLayout(specLayout);
    m_lblSpecStatus = new QLabel(tr("No file loaded."), m_grpSpec);
    m_lblSpecStatus->setWordWrap(true);
    specOuter->addWidget(m_lblSpecStatus);
    mainLayout->addWidget(m_grpSpec);

    // 4. Scaling factor and test energy (both modes)
    QGridLayout *testGrid = new QGridLayout();
    QLabel *lblScale = new QLabel(tr("Efficiency Scaling Factor:"), this);
    m_spinScaling = new QDoubleSpinBox(this);
    m_spinScaling->setRange(1e-6, 1e6);
    m_spinScaling->setValue(1.0);
    m_spinScaling->setDecimals(6);
    m_spinScaling->setToolTip(tr("Multiplies the efficiency (e.g. to turn a relative efficiency curve into an absolute one)."));
    connect(m_spinScaling, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &EfficiencyDialog::updateTestCalculation);

    QLabel *lblTest = new QLabel(tr("Test Energy (keV):"), this);
    m_spinTestEnergy = new QDoubleSpinBox(this);
    m_spinTestEnergy->setRange(1.0, 20000.0);
    m_spinTestEnergy->setValue(1332.5);
    m_spinTestEnergy->setDecimals(1);
    m_lblTestResult = new QLabel(tr("Efficiency: -"), this);
    connect(m_spinTestEnergy, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this, &EfficiencyDialog::updateTestCalculation);

    testGrid->addWidget(lblScale, 0, 0);
    testGrid->addWidget(m_spinScaling, 0, 1);
    testGrid->addWidget(lblTest, 1, 0);
    testGrid->addWidget(m_spinTestEnergy, 1, 1);
    testGrid->addWidget(m_lblTestResult, 1, 2);
    testGrid->setColumnStretch(2, 1);
    mainLayout->addLayout(testGrid);

    // Dialog buttons
    QHBoxLayout *btnLayout = new QHBoxLayout();
    QPushButton *btnApply = new QPushButton(tr("Apply"), this);
    btnApply->setFont(dlgFont);
    QPushButton *btnOk = new QPushButton(tr("OK"), this);
    btnOk->setFont(dlgFont);
    QPushButton *btnCancel = new QPushButton(tr("Cancel"), this);
    btnCancel->setFont(dlgFont);

    connect(btnApply, &QPushButton::clicked, this, [this]() { applySettings(); });
    connect(btnOk, &QPushButton::clicked, this, &EfficiencyDialog::onAccept);
    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);

    btnLayout->addStretch(1);
    btnLayout->addWidget(btnApply);
    btnLayout->addWidget(btnOk);
    btnLayout->addWidget(btnCancel);
    mainLayout->addLayout(btnLayout);

    onTypeChanged();
}

void EfficiencyDialog::onTypeChanged()
{
    m_grpPoly->setEnabled(m_radioPoly->isChecked());
    m_grpSpec->setEnabled(m_radioSpec->isChecked());
    updateTestCalculation();
}

void EfficiencyDialog::loadCurrentConfig()
{
    const EfficiencyConfig &cfg = efficiencyConfig();

    if (cfg.type == EfficiencyType::Polynomial) {
        m_radioPoly->setChecked(true);
    } else if (cfg.type == EfficiencyType::Spectrum) {
        m_radioSpec->setChecked(true);
    } else {
        m_radioNone->setChecked(true);
    }

    for (std::size_t i = 0; i < m_editCoeffs.size(); ++i) {
        const double v = (i < cfg.coeffs.size()) ? cfg.coeffs[i] : 0.0;
        m_editCoeffs[i]->setText(QString::number(v, 'g', 12));
    }

    m_editSpecPath->setText(cfg.spectrumFile);
    m_specData = cfg.spectrumData;
    m_specLoadedPath = cfg.spectrumData.empty() ? QString() : cfg.spectrumFile;
    if (!m_specData.empty()) m_lblSpecStatus->setText(spectrumStatusText(m_specData));
    m_spinScaling->setValue(cfg.scalingFactor > 0.0 ? cfg.scalingFactor : 1.0);
    onTypeChanged();
}

EfficiencyConfig EfficiencyDialog::configFromUi() const
{
    EfficiencyConfig cfg;
    if (m_radioPoly->isChecked()) {
        cfg.type = EfficiencyType::Polynomial;
    } else if (m_radioSpec->isChecked()) {
        cfg.type = EfficiencyType::Spectrum;
    }
    for (auto *edit : m_editCoeffs) {
        cfg.coeffs.push_back(QLocale::c().toDouble(edit->text().trimmed()));
    }
    // Drop trailing zero terms (they do not change the curve)
    while (!cfg.coeffs.empty() && cfg.coeffs.back() == 0.0) cfg.coeffs.pop_back();
    cfg.spectrumFile = m_editSpecPath->text().trimmed();
    cfg.spectrumData = m_specData;
    cfg.scalingFactor = m_spinScaling->value();
    return cfg;
}

void EfficiencyDialog::updateTestCalculation()
{
    if (m_radioNone->isChecked()) {
        m_lblTestResult->setText(tr("Efficiency: - (no correction)"));
        return;
    }
    const EfficiencyConfig cfg = configFromUi();
    double eff = 1.0;
    if (!evaluateEfficiency(cfg, m_spinTestEnergy->value(), eff)) {
        m_lblTestResult->setText(cfg.type == EfficiencyType::Spectrum
                                     ? tr("Efficiency: - (no value at this energy)")
                                     : tr("Efficiency: - (enter coefficients)"));
        return;
    }
    m_lblTestResult->setText(QString("Efficiency: %1  (%2 %)").arg(eff, 0, 'g', 5).arg(eff * 100.0, 0, 'g', 5));
}

void EfficiencyDialog::loadSpectrumFromPath(bool showErrors)
{
    const QString path = m_editSpecPath->text().trimmed();
    if (path.isEmpty()) {
        m_specData.clear();
        m_specLoadedPath.clear();
        m_lblSpecStatus->setText(tr("No file loaded."));
        updateTestCalculation();
        return;
    }
    if (path == m_specLoadedPath && !m_specData.empty()) return;

    std::vector<double> data;
    QString err;
    if (!loadEfficiencySpectrum(path, data, err)) {
        m_specData.clear();
        m_specLoadedPath.clear();
        m_lblSpecStatus->setText(tr("Not loaded: %1").arg(err));
        if (showErrors) QMessageBox::warning(this, tr("Efficiency Spectrum"), err);
    } else {
        m_specData = data;
        m_specLoadedPath = path;
        m_lblSpecStatus->setText(spectrumStatusText(data));
    }
    updateTestCalculation();
}

void EfficiencyDialog::onBrowseSpectrum()
{
    QString remotePath;
    bool isRemote = false;
    QString fileName = NuFileDialog::getOpenSpectrum(this, tr("Select Efficiency Spectrum File"), "", &remotePath, &isRemote);
    if (!fileName.isEmpty()) {
        m_editSpecPath->setText(fileName);
        loadSpectrumFromPath(true);
    }
}

void EfficiencyDialog::onSpectrumPathEdited()
{
    loadSpectrumFromPath(false);
}

// Coefficient files: numbers separated by spaces, commas or new lines, A0 first;
// lines starting with '#' or '!' are comments. Missing high-order terms are zero.
void EfficiencyDialog::onLoadFile()
{
    QString remotePath;
    bool isRemote = false;
    QString fileName = NuFileDialog::getOpenFileName(this, tr("Load Efficiency Polynomial"), "",
        tr("Efficiency Files (*.eff *.txt);;All Files (*)"), nullptr, &remotePath, &isRemote);
    if (fileName.isEmpty()) return;

    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("Error"), tr("Could not open efficiency file: %1").arg(fileName));
        return;
    }

    std::vector<double> values;
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#') || line.startsWith('!')) continue;
        const QStringList tokens = line.split(QRegularExpression("[\\s,;]+"), Qt::SkipEmptyParts);
        for (const QString &tok : tokens) {
            bool ok = false;
            const double v = QLocale::c().toDouble(tok, &ok);
            if (ok) values.push_back(v);
        }
    }

    if (values.empty()) {
        QMessageBox::warning(this, tr("Load Efficiency Polynomial"),
                             tr("No coefficients found in %1. The current coefficients are unchanged.").arg(fileName));
        return;
    }
    if (values.size() > m_editCoeffs.size()) {
        QMessageBox::warning(this, tr("Load Efficiency Polynomial"),
                             tr("%1 holds %2 numbers, but at most %3 coefficients (A0-A5) are supported. "
                                "The current coefficients are unchanged.")
                                 .arg(fileName).arg(values.size()).arg(m_editCoeffs.size()));
        return;
    }
    for (std::size_t i = 0; i < m_editCoeffs.size(); ++i) {
        m_editCoeffs[i]->setText(QString::number(i < values.size() ? values[i] : 0.0, 'g', 12));
    }
    m_radioPoly->setChecked(true);
    updateTestCalculation();
}

void EfficiencyDialog::onSaveFile()
{
    QString remotePath;
    bool isRemote = false;
    QString fileName = NuFileDialog::getSaveFileName(this, tr("Save Efficiency Polynomial"), "",
        tr("Efficiency Files (*.eff);;Text Files (*.txt)"), nullptr, &remotePath, &isRemote);
    if (fileName.isEmpty()) return;

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("Error"), tr("Could not write efficiency file: %1").arg(fileName));
        return;
    }

    QTextStream out(&file);
    out << "# Efficiency polynomial coefficients A0..A5: ln(Eff) = sum( A[i] * (ln E)^i ), E in keV\n";
    for (auto *edit : m_editCoeffs) {
        out << QString::number(QLocale::c().toDouble(edit->text().trimmed()), 'g', 12) << "\n";
    }
    file.close();

    if (isRemote && !remotePath.isEmpty()) {
        NuFileDialog::finishRemoteSave(fileName, remotePath, nullptr, this);
    }
}

bool EfficiencyDialog::applySettings()
{
    if (m_radioSpec->isChecked()) loadSpectrumFromPath(true);
    EfficiencyConfig cfg = configFromUi();

    if (cfg.type == EfficiencyType::Polynomial && cfg.coeffs.empty()) {
        QMessageBox::warning(this, windowTitle(), tr("Enter the polynomial coefficients first."));
        return false;
    }
    if (cfg.type == EfficiencyType::Spectrum && cfg.spectrumData.empty()) {
        QMessageBox::warning(this, windowTitle(), tr("Load a valid efficiency spectrum first."));
        return false;
    }
    efficiencyConfig() = cfg;

    QString desc;
    if (cfg.type == EfficiencyType::Polynomial) {
        QStringList c;
        for (double v : cfg.coeffs) c << QString::number(v, 'g', 8);
        desc = QString("polynomial ln(Eff) = sum(A[i]*(ln E)^i), A = %1").arg(c.join(", "));
    } else if (cfg.type == EfficiencyType::Spectrum) {
        desc = QString("spectrum %1 (%2 keV)").arg(QFileInfo(cfg.spectrumFile).fileName()).arg(cfg.spectrumData.size());
    } else {
        desc = "off";
    }
    if (cfg.type != EfficiencyType::None && cfg.scalingFactor != 1.0) {
        desc += QString(", scaling %1").arg(cfg.scalingFactor);
    }
    CommandPrompt::logInfo("DE", QString("Efficiency correction %1.").arg(desc));
    return true;
}

void EfficiencyDialog::onAccept()
{
    if (applySettings()) accept();
}
