#ifndef EFFICIENCYDIALOG_H
#define EFFICIENCYDIALOG_H

#include <QDialog>
#include <vector>
#include <QString>

class QRadioButton;
class QDoubleSpinBox;
class QLineEdit;
class QLabel;
class QPushButton;
class QGroupBox;
class QMainCanvas;

enum class EfficiencyType {
    None = 0,
    Polynomial = 1,
    Spectrum = 2
};

// Efficiency correction (DE), as legacy Xtrackn effcor.F: reported peak areas are
// divided by the full-energy-peak efficiency at the peak energy.
struct EfficiencyConfig {
    EfficiencyType type{EfficiencyType::None};
    std::vector<double> coeffs;         // A0..A5: ln(Eff) = sum( A[i] * (ln E)^i ), E in keV
    QString spectrumFile;
    std::vector<double> spectrumData;   // efficiency per keV: element k is E = k keV
    double scalingFactor{1.0};          // multiplies the efficiency
};

// The efficiency correction in force (shared by integration, fitting and logging).
inline EfficiencyConfig& efficiencyConfig()
{
    static EfficiencyConfig config;
    return config;
}

// Efficiency at energyKeV for a given configuration. Returns false when the
// configuration is off, or gives no usable (positive) value at that energy.
bool evaluateEfficiency(const EfficiencyConfig &cfg, double energyKeV, double &outEff);

// True when a correction is set up (Polynomial, or Spectrum with data loaded).
bool efficiencyCorrectionActive();

// "area(err)" divided by the efficiency in force at energyKeV, formatted like the raw
// area columns; "-" when no efficiency is available at that energy.
QString efficiencyCorrectedAreaText(double area, double areaErr, double energyKeV);

// Reads an efficiency spectrum (1 keV/ch). Rejects unreadable files, negative values and
// files without any positive value. Zero channels mean "no efficiency at that energy".
bool loadEfficiencySpectrum(const QString &path, std::vector<double> &outData, QString &outError);

class EfficiencyDialog : public QDialog {
    Q_OBJECT

public:
    explicit EfficiencyDialog(QMainCanvas *mainCanvas, QWidget *parent = nullptr);
    ~EfficiencyDialog() override = default;

private slots:
    void onTypeChanged();
    void updateTestCalculation();
    void onLoadFile();
    void onSaveFile();
    void onBrowseSpectrum();
    void onSpectrumPathEdited();
    bool applySettings();
    void onAccept();

private:
    void setupUI();
    void loadCurrentConfig();
    EfficiencyConfig configFromUi() const;
    void loadSpectrumFromPath(bool showErrors);

    QMainCanvas        *m_mainCanvas{nullptr};

    QRadioButton       *m_radioNone{nullptr};
    QRadioButton       *m_radioPoly{nullptr};
    QRadioButton       *m_radioSpec{nullptr};

    QGroupBox          *m_grpPoly{nullptr};
    std::vector<QLineEdit*> m_editCoeffs;

    QDoubleSpinBox     *m_spinTestEnergy{nullptr};
    QLabel             *m_lblTestResult{nullptr};

    QGroupBox          *m_grpSpec{nullptr};
    QLineEdit          *m_editSpecPath{nullptr};
    QLabel             *m_lblSpecStatus{nullptr};
    std::vector<double> m_specData;     // loaded from m_specLoadedPath
    QString             m_specLoadedPath;

    QDoubleSpinBox     *m_spinScaling{nullptr};
};

#endif // EFFICIENCYDIALOG_H
