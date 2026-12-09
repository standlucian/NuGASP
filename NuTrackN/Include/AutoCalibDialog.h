#ifndef AUTOCALIBDIALOG_H
#define AUTOCALIBDIALOG_H

#include <QDialog>
#include <vector>
#include <QString>

class QComboBox;
class QRadioButton;
class QLineEdit;
class QDoubleSpinBox;
class QTableWidget;
class QLabel;
class QPushButton;
class QMainCanvas;
class TracknHistogram;

struct StandardIsotope {
    QString sourceName;   // short catalog name (e.g. "152Eu")
    QString name;         // combo-box label
    std::vector<double> energies;
    std::vector<double> errors;
};

// Inputs for the AK pattern match (legacy autoECALIBRATION).
struct AutoCalibParams {
    std::vector<double> energies;   // reference lines (keV), sorted, unique
    double minSlope{0.20};          // keV/ch
    double maxSlope{2.00};          // keV/ch
    double maxOffset{150.0};        // keV
    double peakSigma{2.5};          // ch, TSpectrum sigma (>= 1)
    double peakThreshold{0.05};     // fraction of the highest peak
};

// Result of the AK pattern match.
struct AutoCalibMatch {
    double a0{0.0};
    double a1{1.0};
    int    matched{0};
    std::vector<double> peakChannels;           // detected peaks, ascending channel
    std::vector<double> peakHeights;
    std::vector<std::pair<int, int>> matches;   // <peak index, energy index>
    int    linesInRange{0};     // reference lines whose predicted channel lies inside the spectrum
    double rmsCh{0.0};          // RMS of matched peaks about the final line (channels)
    int    runnerUpMatched{0};  // most lines matched by a different calibration (sharing <= 1 pair)
    double runnerUpA0{0.0};
    double runnerUpA1{0.0};
    double matchTolCh{3.0};     // peak-to-line association tolerance used (channels)
    QString error;                              // set when the match fails

    // Two matched lines always fit a straight line, so a 2-line match cannot be cross-checked.
    bool isVerifiable() const { return matched >= 3; }
    // A match of 3+ lines is unambiguous when it beats every different calibration by at least
    // 2 lines and its peaks sit tightly on the line. Tested on 152Eu / 133Ba / 60Co / 137Cs
    // spectra against every catalog source: true matches lead by 2-8 lines with RMS <= 0.41 ch;
    // chance matches of a wrong source lead by 0-1, or by 2 with RMS >= 1.5 ch.
    bool isUnambiguous() const {
        return matched >= 3 && matched >= runnerUpMatched + 2 && rmsCh <= 0.2 * matchTolCh;
    }
};

class AutoCalibDialog : public QDialog {
    Q_OBJECT

public:
    explicit AutoCalibDialog(QMainCanvas *mainCanvas, QWidget *parent = nullptr);
    ~AutoCalibDialog() override = default;

    // Hand-off to AutoTrace / TrackFit (DT): set when the user clicks "Refine in DT".
    // The caller opens DT seeded with this linear calibration and reference lines.
    bool refineRequested() const { return m_refineRequested; }
    double refineOffset() const { return m_bestA0; }
    double refineGain() const { return m_bestA1; }
    // Catalog source name when a standard source was used; empty for manual / file energies.
    QString refineSourceName() const { return m_refineSourceName; }
    const std::vector<double>& refineEnergies() const { return m_refineEnergies; }

    // Peak search + combinatorial pattern match + linear least squares, without UI.
    // Shared by the dialog and by AT. Returns false (with out.error set) on failure.
    static bool matchPeaks(TracknHistogram *hist, const AutoCalibParams &params, AutoCalibMatch &out);

private slots:
    void onSourceTypeChanged();
    void onBrowseFile();
    void runSearchAndMatch();
    void applyCalibration();
    void requestRefineInDT();

private:
    void setupUI();
    void initIsotopes();
    std::vector<double> getSelectedReferenceEnergies() const;
    void storeSessionState(const std::vector<double> &energies) const;
    void loadReferenceSettings();
    void saveReferenceSettings() const;

    QMainCanvas            *m_mainCanvas{nullptr};
    std::vector<StandardIsotope> m_isotopes;

    QRadioButton           *m_radioSource{nullptr};
    QRadioButton           *m_radioManual{nullptr};
    QRadioButton           *m_radioFile{nullptr};

    QComboBox              *m_comboSources{nullptr};
    QLineEdit              *m_editManualEnergies{nullptr};
    QLineEdit              *m_editFilePath{nullptr};

    QDoubleSpinBox         *m_spinMinSlope{nullptr};
    QDoubleSpinBox         *m_spinMaxSlope{nullptr};
    QDoubleSpinBox         *m_spinMaxOffset{nullptr};

    QDoubleSpinBox         *m_spinSigma{nullptr};
    QDoubleSpinBox         *m_spinThreshold{nullptr};

    QTableWidget           *m_tableMatches{nullptr};
    QLabel                 *m_lblResultStatus{nullptr};
    QPushButton            *m_btnApply{nullptr};
    QPushButton            *m_btnRefine{nullptr};

    double m_bestA0{0.0};
    double m_bestA1{1.0};
    double m_bestA2{0.0};
    int    m_matchedCount{0};

    bool                m_refineRequested{false};
    QString             m_refineSourceName;
    std::vector<double> m_refineEnergies;

    // Inputs of the last successful search; Apply / Refine use these, and are disabled
    // as soon as any input changes.
    QString             m_matchSourceName;
    std::vector<double> m_matchEnergies;
    void invalidateResult();
};

#endif // AUTOCALIBDIALOG_H
