#ifndef TRACKNHISTOGRAM_H
#define TRACKNHISTOGRAM_H

#include "TH1F.h"
#include <string>
#include <vector>

struct CalibSegment {
    Double_t maxChannel{1e9};
    std::vector<Double_t> coeffs; // [a0, a1, a2, a3, ...]
};

/**
 * @brief TracknHistogram extends ROOT's TH1F with gamma-spectroscopy metadata,
 *        calibration management, and event handling for NuTrackN.
 */
class TracknHistogram : public TH1F
{
public:
    TracknHistogram();
    TracknHistogram(const char *name, const char *title, Int_t nbins, Double_t xlow, Double_t xup);
    TracknHistogram(const TracknHistogram &other);
    TracknHistogram &operator=(const TracknHistogram &other);
    virtual ~TracknHistogram() override = default;

    /**
     * @brief Clones the histogram while preserving the TracknHistogram runtime type.
     */
    TObject* Clone(const char *newname = "") const override;

    /**
     * @brief Handles mouse and canvas interaction events for this histogram.
     */
    void ExecuteEvent(Int_t event, Int_t px, Int_t py) override;

    /**
     * @brief Sets the polynomial energy calibration coefficients: E(ch) = a0 + a1*ch + a2*ch^2
     */
    void SetCalibration(Double_t a0, Double_t a1, Double_t a2 = 0.0);

    /**
     * @brief Sets piecewise polynomial energy calibration segments (e.g. from GASP .mcal).
     */
    void SetSegmentedCalibration(const std::vector<CalibSegment> &segments);

    /**
     * @brief Clears / disables energy calibration, reverting readouts to raw channels.
     */
    void ClearCalibration();

    /**
     * @brief Returns the active calibration segments.
     */
    const std::vector<CalibSegment> &GetCalibrationSegments() const { return fCalibSegments; }

    /**
     * @brief Converts a spectrum channel number to energy (keV) using current calibration.
     */
    Double_t ChannelToEnergy(Double_t channel) const;

    /**
     * @brief Converts energy (keV) to the corresponding spectrum channel number.
     */
    Double_t EnergyToChannel(Double_t energy) const;

    bool IsCalibrated() const { return fIsCalibrated; }
    Double_t GetCalibA0() const { return fCalibA0; }
    Double_t GetCalibA1() const { return fCalibA1; }
    Double_t GetCalibA2() const { return fCalibA2; }

    void SetSourceFilePath(const std::string &path) { fSourceFilePath = path; }
    const std::string &GetSourceFilePath() const { return fSourceFilePath; }

    /**
     * @brief Records which spectrum of its source file this is (GASP multi-spectrum files such as
     *        G0.0123 hold one spectrum per detector, so index = detector number). LoadFromData()
     *        resets it, so projections and other derived spectra carry no detector.
     */
    void SetSpectrumSource(int index, int countInFile) { fSpectrumIndex = index; fSpectrumCount = countInFile; }
    int GetSpectrumIndex() const { return fSpectrumIndex; }
    bool IsFromMultiSpectrumFile() const { return fSpectrumCount > 1 && fSpectrumIndex >= 0; }

    /**
     * @brief Loads spectrum data from an in-memory vector of channel counts.
     * @param data Vector of channel count values.
     * @param sourcePath Optional path to the source file for display/provenance.
     * @return True if data was non-empty and loaded, false otherwise.
     */
    bool LoadFromData(const std::vector<double> &data, const std::string &sourcePath = "");

    /**
     * @brief Returns an in-memory vector of channel counts from bin 1 to NbinsX.
     */
    std::vector<double> GetBinData() const;

private:
    bool fIsCalibrated{false};
    Double_t fCalibA0{0.0};
    Double_t fCalibA1{1.0};
    Double_t fCalibA2{0.0};
    std::string fSourceFilePath;
    int fSpectrumIndex{-1};
    int fSpectrumCount{0};
    std::vector<CalibSegment> fCalibSegments;
};

#endif // TRACKNHISTOGRAM_H
