#ifndef TRACKFITDIALOG_H
#define TRACKFITDIALOG_H

#include <QDialog>
#include <QWidget>
#include <QString>
#include <vector>

class QTableWidget;
class QTableWidgetItem;
class QComboBox;
class QCheckBox;
class QDoubleSpinBox;
class QSpinBox;
class QLabel;
class QPushButton;
class QGroupBox;
class QScrollArea;
class QGridLayout;
class QMainCanvas;
class TracknHistogram;

/**
 * @brief Represents a reference gamma-ray emission line.
 */
struct ReferenceGamma {
    double energy{0.0};    // Energy in keV
    QString label;         // Source label (e.g., "152Eu 121.78")
    bool enabled{true};    // Whether this line is enabled by default
    double uncertainty{0.0}; // Energy uncertainty in keV (0 = unknown)
};

/**
 * @brief Analysis result for a single reference peak during TrackFit / AutoTrace,
 *        including local spectrum slice and Gaussian fit parameters for visual inspection.
 */
struct TrackFitPeakResult {
    double refEnergy{0.0};       // Reference energy (keV)
    double refEnergyErr{0.0};    // Reference energy uncertainty (keV, 0 = unknown)
    double expectedChannel{0.0};  // Channel predicted from current calibration / gain
    double fittedCentroid{0.0};   // Fitted Gaussian centroid channel (the coupled position with the Coupled engine)
    double singleCentroid{0.0};   // Centroid of this line's own single-peak fit. The residuals (and AT's wrong-peak
                                  // check) use it: coupled positions lie on the calibration and show no residual
    double centroidErr{0.0};      // Centroid uncertainty
    double fwhmChannel{0.0};      // Fitted FWHM in channels
    double fwhmEnergy{0.0};       // Fitted FWHM in keV
    double netArea{0.0};          // Peak net area counts
    double netAreaErr{0.0};       // Net area uncertainty
    double calcEnergy{0.0};       // Recalibrated energy from polynomial fit (keV)
    double residualEnergy{0.0};   // Residual: E_calc - E_ref (keV)
    bool isIncluded{true};        // Included in the regression fit
    QString status;               // "Matched", "Low Counts", "Out of Range", "Excluded"

    // Visual fit parameters for interactive inspection
    int fitStartBin{0};
    int fitEndBin{0};
    std::vector<double> localCounts;
    double fitAmplitude{0.0};
    double fitSigma{0.0};
    double fitBaselineOffset{0.0};
    double fitBaselineSlope{0.0};
};

/**
 * @brief Outcome of a non-interactive AutoTrace run (used by AT).
 */
struct TrackFitAutoResult {
    bool ok{false};
    int matched{0};              // peaks found and fitted
    int used{0};                 // peaks used in the calibration polynomial
    int requested{0};            // enabled reference lines
    int order{0};                // polynomial order actually fitted
    double rmsKeV{0.0};
    std::vector<double> coeffs;  // A0, A1, ...
    QString engine;              // "coupled" or "independent"
    QString note;                // coupled-fit fallback reason, if any
    QString error;               // set when ok == false
};

/**
 * @brief Interactive visual widget rendering a single fitted peak region
 *        with raw spectrum counts, overlaid Gaussian curve, baseline, centroid,
 *        and residual badge.
 */
class PeakFitTileWidget : public QWidget
{
    Q_OBJECT

public:
    explicit PeakFitTileWidget(int peakIndex = -1, bool isInteractive = false, QWidget *parent = nullptr);
    ~PeakFitTileWidget() override = default;

    void setPeakData(const TrackFitPeakResult &res, int peakIndex);
    void clearData();
    int getPeakIndex() const { return m_peakIndex; }
    void setShowFooter(bool show) { m_showFooter = show; update(); }
    bool getShowFooter() const { return m_showFooter; }

signals:
    void tileClicked(int peakIndex);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    int m_peakIndex{-1};
    bool m_isInteractive{false};
    bool m_hasData{false};
    bool m_showFooter{true};
    TrackFitPeakResult m_res;
};

/**
 * @brief Dedicated visual inspection modal dialog that opens automatically
 *        upon running AutoTrace, showing all fitted peaks simultaneously in a
 *        multi-column scrollable grid (Xtrackn style).
 */
class TrackFitInspectionDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TrackFitInspectionDialog(const std::vector<TrackFitPeakResult> &peakResults,
                                     int polyOrder = 1,
                                     bool allowExactFit = false,
                                     QWidget *parent = nullptr);
    ~TrackFitInspectionDialog() override = default;

    const std::vector<TrackFitPeakResult>& getResults() const { return m_peaks; }
    const std::vector<double>& getCalibCoeffs() const { return m_calibCoeffs; }
    int getPolyOrder() const { return m_polyOrder; }
    double getRmsResidual() const { return m_rmsResidual; }
    bool isAccepted() const { return m_accepted; }

private slots:
    void onTileClicked(int peakIndex);
    void onPolyOrderChanged(int orderIndex);
    void onAcceptCalibration();

private:
    void recalculateRegression();
    void updateHeaderAndTiles();

    std::vector<TrackFitPeakResult> m_peaks;
    std::vector<double> m_calibCoeffs;
    int m_polyOrder{1};
    bool m_allowExactFit{false};
    double m_rmsResidual{0.0};
    bool m_accepted{false};

    QLabel *m_lblSummary{nullptr};
    QLabel *m_lblEquation{nullptr};
    QLabel *m_lblRms{nullptr};
    QComboBox *m_comboPolyOrder{nullptr};
    std::vector<PeakFitTileWidget*> m_tiles;
};

/**
 * @brief AutoTrace / TrackFit calibration manager dialog (DT).
 *
 * Automates reference peak search, Gaussian + background fitting,
 * multi-order polynomial energy calibration,
 * visual fit inspection, and residuals analysis.
 */
class TrackFitDialog : public QDialog
{
    Q_OBJECT

public:
    explicit TrackFitDialog(QMainCanvas *mainCanvas,
                            TracknHistogram *activeHistogram,
                            int currentDetId = 0,
                            QWidget *parent = nullptr);
    ~TrackFitDialog() override = default;

    // Seeding hooks for the AK -> DT hand-off
    void setInitialCalibration(double offset, double gain);
    bool selectSourceByName(const QString &name);          // catalog short name, e.g. "152Eu"
    void setCustomReferenceEnergies(const std::vector<double> &energies);

    // AT hooks: load a saved reference list / settings, then trace, fit and apply
    // to the active spectrum without any dialog. The calibration is left unchanged
    // when the run fails.
    void setReferenceLines(const std::vector<ReferenceGamma> &lines, const QString &sourceName);
    void setTraceSettings(int searchWindow, double fitWidth, int polyOrder, bool coupledFit);
    TrackFitAutoResult runAutomatic();

public slots:
    void onAutoTraceClicked();
    void onSeedFromAKClicked();          // AK pattern match on this line list -> seed -> Auto-Trace

private slots:
    void onSourcePresetChanged(int index);
    void onAddCustomLine();
    void onRemoveSelectedLine();
    void onViewAllFitsClicked();
    void onPolyOrderChanged(int order);
    void onTableItemChanged(QTableWidgetItem *item);
    void onTableSelectionChanged();
    void onTileClicked(int peakIndex);
    void onToggleCurrentInclude();
    void onApplyActiveClicked();
    void onApplyAllClicked();
    void onSaveClicked();

private:
    void initSourcePresets();
    void updateReferenceList(const std::vector<ReferenceGamma> &lines);
    void refreshTableDisplay();
    void updateInspectorView(int row);
    void refreshGridTiles();
    bool fitPeakAtChannel(double expectedCh, double searchTolCh, double fitWindowFwhm,
                          TrackFitPeakResult &outRes);
    void performPolynomialFit();
    int runTrace(QString &warning);            // Pass 1 + Pass 2 (+ coupled refit), no UI
    bool runCoupledRefit(QString &note);
    void refitCoupledAfterEdit();                // redo the coupled fit after include/order edits       // Xtrackn boundfit via RunByRunEngine
    double predictChannel(double energy) const;
    void storeSessionState() const;
    bool applyToActiveSpectrum(bool logMessage = true);

    QMainCanvas *m_mainCanvas{nullptr};
    TracknHistogram *m_activeHist{nullptr};
    int m_currentDetId{0};

    // UI Widgets - Controls
    QComboBox *m_comboPreset{nullptr};
    QDoubleSpinBox *m_spinInitGain{nullptr};
    QDoubleSpinBox *m_spinInitOffset{nullptr};
    QSpinBox *m_spinSearchWindow{nullptr};
    QDoubleSpinBox *m_spinFitWidth{nullptr};
    QComboBox *m_comboPolyOrder{nullptr};
    QComboBox *m_comboEngine{nullptr};
    QCheckBox *m_chkAllowExact{nullptr};

    // Table & Live Inspector (Tab 1)
    QTableWidget *m_tablePeaks{nullptr};
    PeakFitTileWidget *m_inspectorTile{nullptr};
    QLabel *m_lblInspectorDetails{nullptr};
    QPushButton *m_btnToggleInclude{nullptr};

    // Multi-Peak Fit Grid (Tab 2)
    QScrollArea *m_gridScrollArea{nullptr};
    QWidget *m_gridContainer{nullptr};
    QGridLayout *m_gridLayout{nullptr};
    std::vector<PeakFitTileWidget*> m_gridTiles;
    QLabel *m_lblGridSummary{nullptr};

    // Regression summary
    QLabel *m_lblEquation{nullptr};
    QLabel *m_lblRmsResidual{nullptr};

    // State
    std::vector<ReferenceGamma> m_currentRefLines;
    std::vector<TrackFitPeakResult> m_peakResults;
    std::vector<double> m_calibCoeffs; // [A0, A1, A2, ...]
    double m_rmsResidualKeV{0.0};
    bool m_fitSuccess{false};
    int m_selectedPeakIndex{0};
    int m_customPresetIndex{0};
    bool m_seedFromHistCalib{false};   // predict channels with the spectrum's full calibration
    QString m_engineNote;              // engine used by the last trace (shown with the RMS)
    bool m_lastCoupled{false};         // last trace used the coupled fit
    QString m_coupledFailure;          // why the coupled fit fell back, if it did
};

#endif // TRACKFITDIALOG_H
