#include "SpectrumImportDialog.h"
#include "Design.h"

#include <QComboBox>
#include <QLabel>
#include <QSpinBox>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QFileInfo>
#include <QDir>
#include <QLocale>
#include <QPainter>
#include <QPen>
#include <QBrush>
#include <QFont>
#include <QPolygonF>
#include <QLinearGradient>

#include <fstream>
#include <sstream>
#include <cmath>
#include <cstring>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <type_traits>

QString spectrumFormatToString(SpectrumFormat format)
{
    switch (format) {
        case SpectrumFormat::LongInt32:  return "32-bit int";
        case SpectrumFormat::ShortInt16: return "16-bit unsigned int";
        case SpectrumFormat::SignedShortInt16: return "16-bit signed int";
        case SpectrumFormat::Ascii:      return "ASCII";
        case SpectrumFormat::Float32:    return "32-bit float";
        case SpectrumFormat::Double64:   return "64-bit double";
        case SpectrumFormat::Auto:       return "Auto";
    }
    return "Unknown";
}

//==============================================================================
// AutoDetectSpectrumFile
//==============================================================================
// Examines file size, binary vs. ASCII heuristics, and byte distributions to
// determine the most probable spectrum format and channel count.
//==============================================================================
SpectrumDetectionResult AutoDetectSpectrumFile(const std::string &filename)
{
    SpectrumDetectionResult res;
    res.filename = filename;

    std::ifstream file(filename, std::ios::binary | std::ios::ate);
    if (!file) {
        res.confidenceReason = "Could not open file for reading.";
        return res;
    }

    const uint64_t fileSize = static_cast<uint64_t>(file.tellg());
    res.fileSize = fileSize;
    file.seekg(0, std::ios::beg);

    if (fileSize == 0) {
        res.confidenceReason = "File is empty (0 bytes).";
        return res;
    }

    // Read up to 8192 bytes to probe encoding
    const std::size_t probeSize = std::min(fileSize, static_cast<uint64_t>(8192));
    std::vector<char> probeBuffer(probeSize);
    file.read(probeBuffer.data(), probeSize);

    // 1. Evaluate ASCII characteristics
    std::size_t printableCount = 0;
    std::size_t whitespaceCount = 0;
    std::size_t nullByteCount = 0;

    for (std::size_t i = 0; i < probeSize; ++i) {
        unsigned char uc = static_cast<unsigned char>(probeBuffer[i]);
        if (uc == 0) {
            nullByteCount++;
        }
        if (std::isprint(uc)) {
            printableCount++;
        } else if (std::isspace(uc)) {
            whitespaceCount++;
        }
    }

    const double textRatio = static_cast<double>(printableCount + whitespaceCount) / probeSize;
    const bool isLikelyAscii = (nullByteCount == 0 && textRatio > 0.98);

    if (isLikelyAscii) {
        // Count numbers in full ASCII file
        file.seekg(0, std::ios::beg);
        std::string line;
        int countTokens = 0;
        std::vector<double> allAscii;

        while (std::getline(file, line)) {
            // Skip common comment lines
            if (line.empty()) continue;
            char first = line.find_first_not_of(" \t\r\n") != std::string::npos
                             ? line[line.find_first_not_of(" \t\r\n")]
                             : ' ';
            if (first == '#' || first == '!' || first == ';' || first == '$') {
                continue;
            }

            std::istringstream iss(line);
            double val;
            while (iss >> val) {
                countTokens++;
                if (allAscii.size() < 100000) {
                    allAscii.push_back(val);
                }
            }
        }

        res.guessedFormat = SpectrumFormat::Ascii;
        res.totalChannelsFound = countTokens;

        // Check exact single-spectrum standard sizes first, then multi-spectrum multiples
        const bool isExactSingleAscii = (countTokens == 1024 || countTokens == 2048 ||
                                         countTokens == 4096 || countTokens == 8192 ||
                                         countTokens == 10240 || countTokens == 16384 ||
                                         countTokens == 32768 || countTokens == 65536);
        if (isExactSingleAscii) {
            res.guessedLength = countTokens;
            res.numSpectra = 1;
        } else if (countTokens > 1024 && countTokens % 65536 == 0 && (countTokens / 65536) <= 64) {
            res.guessedLength = 65536;
            res.numSpectra = countTokens / 65536;
        } else if (countTokens > 1024 && countTokens % 32768 == 0 && (countTokens / 32768) <= 64) {
            res.guessedLength = 32768;
            res.numSpectra = countTokens / 32768;
        } else if (countTokens > 1024 && countTokens % 16384 == 0 && (countTokens / 16384) <= 128) {
            res.guessedLength = 16384;
            res.numSpectra = countTokens / 16384;
        } else if (countTokens > 1024 && countTokens % 10240 == 0) {
            res.guessedLength = 10240;
            res.numSpectra = countTokens / 10240;
        } else if (countTokens > 1024 && countTokens % 8192 == 0 && (countTokens / 8192) <= 128) {
            res.guessedLength = 8192;
            res.numSpectra = countTokens / 8192;
        } else if (countTokens > 1024 && countTokens % 4096 == 0) {
            res.guessedLength = 4096;
            res.numSpectra = countTokens / 4096;
        } else if (countTokens > 1024 && countTokens % 2048 == 0) {
            res.guessedLength = 2048;
            res.numSpectra = countTokens / 2048;
        } else if (countTokens > 1024 && countTokens % 1024 == 0) {
            res.guessedLength = 1024;
            res.numSpectra = countTokens / 1024;
        } else {
            if (countTokens <= 1024) res.guessedLength = 1024;
            else if (countTokens <= 2048) res.guessedLength = 2048;
            else if (countTokens <= 4096) res.guessedLength = 4096;
            else if (countTokens <= 8192) res.guessedLength = 8192;
            else if (countTokens <= 10240) res.guessedLength = 10240;
            else if (countTokens <= 16384) res.guessedLength = 16384;
            else if (countTokens <= 32768) res.guessedLength = 32768;
            else if (countTokens <= 65536) res.guessedLength = 65536;
            else res.guessedLength = countTokens;
            res.numSpectra = 1;
        }

        if (res.numSpectra > 1) {
            res.confidenceReason = QString("Multi-spectrum ASCII: %1 spectra of %2 channels (%3 values total)")
                                       .arg(res.numSpectra).arg(res.guessedLength).arg(countTokens);
        } else {
            res.confidenceReason = QString("ASCII text: found %1 numeric values").arg(countTokens);
        }
        ReadSpectrumData(filename, SpectrumFormat::Ascii, res.guessedLength, 0, res.sampleCounts);
        return res;
    }

    // 2. Binary File Heuristics
    // Check whether 4-byte binary words represent IEEE-754 floats rather than 32-bit integers
    SpectrumFormat fourByteFormat = SpectrumFormat::LongInt32;
    QString fourByteFormatLabel = "32-bit int";
    if (fileSize % 4 == 0 && probeSize >= 4) {
        std::size_t nonZeroWords = 0;
        std::size_t hugeIntWords = 0;
        std::size_t validFloatWords = 0;
        const std::size_t numWords = probeSize / 4;
        for (std::size_t w = 0; w < numWords; ++w) {
            uint32_t uval = 0;
            float fval = 0.0f;
            std::memcpy(&uval, probeBuffer.data() + w * 4, 4);
            std::memcpy(&fval, probeBuffer.data() + w * 4, 4);
            if (uval != 0) {
                nonZeroWords++;
                if (uval > 100000000U) {
                    hugeIntWords++;
                }
                if (std::isfinite(fval) && std::abs(fval) >= 1e-4f && std::abs(fval) <= 1e9f) {
                    validFloatWords++;
                }
            }
        }
        if (nonZeroWords > 0 &&
            static_cast<double>(hugeIntWords) / nonZeroWords > 0.80 &&
            static_cast<double>(validFloatWords) / nonZeroWords > 0.80) {
            fourByteFormat = SpectrumFormat::Float32;
            fourByteFormatLabel = "32-bit float";
        }
    }

    // Check known 4-byte size multiples (4 bytes per channel)
    int candidateChannels32 = static_cast<int>(fileSize / 4);

    bool matchesStandard32 = false;
    if (fileSize == 4096)   { res.guessedLength = 1024; matchesStandard32 = true; }
    else if (fileSize == 8192)  { res.guessedLength = 2048; matchesStandard32 = true; }
    else if (fileSize == 16384) { res.guessedLength = 4096; matchesStandard32 = true; }
    else if (fileSize == 32768) { res.guessedLength = 8192; matchesStandard32 = true; }
    else if (fileSize == 40960) { res.guessedLength = 10240; matchesStandard32 = true; } // NuTrackN/XTrackN standard
    else if (fileSize == 65536) { res.guessedLength = 16384; matchesStandard32 = true; }
    else if (fileSize == 131072){ res.guessedLength = 32768; matchesStandard32 = true; }
    else if (fileSize == 262144){ res.guessedLength = 65536; matchesStandard32 = true; } // 64k channels

    if (matchesStandard32) {
        res.guessedFormat = fourByteFormat;
        res.totalChannelsFound = res.guessedLength;
        res.numSpectra = 1;
        res.confidenceReason = QString("Binary: exact match for %1-channel %2 spectrum (%3 bytes)")
                                   .arg(res.guessedLength).arg(fourByteFormatLabel).arg(fileSize);
        ReadSpectrumData(filename, res.guessedFormat, res.guessedLength, 0, res.sampleCounts);
        return res;
    }

    // Check multi-spectrum 4-byte files (divisible by 4 bytes/channel)
    if (fileSize % 4 == 0 && candidateChannels32 > 1024) {
        res.guessedFormat = fourByteFormat;
        res.totalChannelsFound = candidateChannels32;
        // Check standard nuclear spectroscopy multi-spectrum detector sizes
        // Prioritize realistic array sizes (e.g. up to ~64 HPGe detectors) from 64k down to 1k
        if (fileSize % (65536 * 4) == 0 && (candidateChannels32 / 65536) <= 64) {
            res.guessedLength = 65536;
            res.numSpectra = candidateChannels32 / 65536;
        } else if (fileSize % (32768 * 4) == 0 && (candidateChannels32 / 32768) <= 64) {
            res.guessedLength = 32768;
            res.numSpectra = candidateChannels32 / 32768;
        } else if (fileSize % (16384 * 4) == 0 && (candidateChannels32 / 16384) <= 128) {
            res.guessedLength = 16384;
            res.numSpectra = candidateChannels32 / 16384;
        } else if (fileSize % (10240 * 4) == 0) {
            res.guessedLength = 10240;
            res.numSpectra = candidateChannels32 / 10240;
        } else if (fileSize % (8192 * 4) == 0 && (candidateChannels32 / 8192) <= 128) {
            res.guessedLength = 8192;
            res.numSpectra = candidateChannels32 / 8192;
        } else if (fileSize % (4096 * 4) == 0) {
            res.guessedLength = 4096;
            res.numSpectra = candidateChannels32 / 4096;
        } else if (fileSize % (2048 * 4) == 0) {
            res.guessedLength = 2048;
            res.numSpectra = candidateChannels32 / 2048;
        } else if (fileSize % (1024 * 4) == 0) {
            res.guessedLength = 1024;
            res.numSpectra = candidateChannels32 / 1024;
        } else {
            res.guessedLength = (candidateChannels32 >= 4096) ? 4096 : candidateChannels32;
            res.numSpectra = std::max(1, candidateChannels32 / res.guessedLength);
        }

        res.confidenceReason = QString("Multi-spectrum binary: %1 spectra of %2 channels (%3, %4 bytes)")
                                   .arg(res.numSpectra).arg(res.guessedLength).arg(fourByteFormatLabel).arg(fileSize);
        ReadSpectrumData(filename, res.guessedFormat, res.guessedLength, 0, res.sampleCounts);
        return res;
    }

    // Check 16-bit integer size multiples (2 bytes per channel)
    if (fileSize % 2 == 0 && fileSize % 4 != 0) {
        res.guessedFormat = SpectrumFormat::ShortInt16;
        res.totalChannelsFound = static_cast<int>(fileSize / 2);
        res.numSpectra = 1;
        res.guessedLength = res.totalChannelsFound;
        res.confidenceReason = QString("Binary: 16-bit integer spectrum (%1 channels, %2 bytes)")
                                   .arg(res.totalChannelsFound).arg(fileSize);
        ReadSpectrumData(filename, SpectrumFormat::ShortInt16, res.guessedLength, 0, res.sampleCounts);
        return res;
    }

    // Default binary fallback to LongInt32
    if (fileSize % 4 == 0) {
        res.guessedFormat = SpectrumFormat::LongInt32;
        res.totalChannelsFound = candidateChannels32;
        res.numSpectra = 1;
        res.guessedLength = (candidateChannels32 >= 10240) ? 10240 : candidateChannels32;
        res.confidenceReason = QString("Binary: divisible by 4 bytes/channel (%1 channels)")
                                   .arg(candidateChannels32);
        ReadSpectrumData(filename, SpectrumFormat::LongInt32, res.guessedLength, 0, res.sampleCounts);
        return res;
    }

    // Generic fallback
    res.guessedFormat = SpectrumFormat::Ascii;
    res.guessedLength = 10240;
    res.numSpectra = 1;
    res.confidenceReason = "Unrecognized byte size; defaulted to standard 10k ASCII.";
    ReadSpectrumData(filename, SpectrumFormat::Ascii, res.guessedLength, 0, res.sampleCounts);
    return res;
}

namespace {
// Reads up to targetLen values of type T for spectrum specIdx in a single bulk read
// (stops early at EOF; non-finite floating-point values are zeroed).
template <typename T>
void ReadBinaryBlock(std::ifstream &file, int specIdx, int targetLen, std::vector<double> &outData)
{
    const uint64_t byteOffset = static_cast<uint64_t>(specIdx) * static_cast<uint64_t>(targetLen) * sizeof(T);
    file.seekg(static_cast<std::streamoff>(byteOffset), std::ios::beg);
    if (!file) return;

    std::vector<T> buf(static_cast<size_t>(targetLen));
    file.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(buf.size() * sizeof(T)));
    const size_t nRead = static_cast<size_t>(file.gcount()) / sizeof(T);

    outData.resize(nRead);
    for (size_t i = 0; i < nRead; ++i) {
        double v = static_cast<double>(buf[i]);
        if constexpr (std::is_floating_point_v<T>) {
            if (!std::isfinite(v)) v = 0.0;
        }
        outData[i] = v;
    }
}
} // namespace

//==============================================================================
// ReadSpectrumData
//==============================================================================
// Reads binary or ASCII spectrum files into a floating-point vector according
// to the requested format, channel limit, and spectrum index.
//==============================================================================
bool ReadSpectrumData(const std::string &filename, SpectrumFormat format, int requestedChannels,
                      int spectrumIndex, std::vector<double> &outData, QString *errorMsg,
                      QString *warningMsg)
{
    outData.clear();
    if (warningMsg) warningMsg->clear();
    std::ifstream file(filename, std::ios::binary);
    if (!file) {
        if (errorMsg) *errorMsg = "Could not open spectrum file.";
        return false;
    }

    const int targetLen = (requestedChannels > 0) ? requestedChannels : 1048576;
    const int specIdx = std::max(0, spectrumIndex);

    switch (format) {
        case SpectrumFormat::LongInt32:   // GASPware L is signed (background-subtracted cuts can be negative)
            ReadBinaryBlock<int32_t>(file, specIdx, targetLen, outData);
            break;
        case SpectrumFormat::ShortInt16:
            ReadBinaryBlock<uint16_t>(file, specIdx, targetLen, outData);
            break;
        case SpectrumFormat::SignedShortInt16:
            ReadBinaryBlock<int16_t>(file, specIdx, targetLen, outData);
            break;
        case SpectrumFormat::Float32:
            ReadBinaryBlock<float>(file, specIdx, targetLen, outData);
            break;
        case SpectrumFormat::Double64:
            ReadBinaryBlock<double>(file, specIdx, targetLen, outData);
            break;
        case SpectrumFormat::Ascii:
        case SpectrumFormat::Auto: {
            file.close();
            std::ifstream asciiFile(filename);
            std::string line;
            double val = 0.0;
            int tokenIndex = 0;
            const int skipTokens = specIdx * targetLen;

            while (std::getline(asciiFile, line)) {
                if (line.empty()) continue;
                char first = line.find_first_not_of(" \t\r\n") != std::string::npos
                                 ? line[line.find_first_not_of(" \t\r\n")]
                                 : ' ';
                if (first == '#' || first == '!' || first == ';' || first == '$') {
                    continue;
                }

                std::istringstream iss(line);
                while (iss >> val) {
                    if (tokenIndex >= skipTokens) {
                        outData.push_back(val);
                        if (static_cast<int>(outData.size()) >= targetLen) break;
                    }
                    tokenIndex++;
                }
                if (static_cast<int>(outData.size()) >= targetLen) break;
            }
            break;
        }
    }

    if (outData.empty()) {
        if (errorMsg) *errorMsg = "File contains no readable numeric data for selected format.";
        return false;
    }

    // A binary spectrum cut short by the end of the file (e.g. the last run of an interrupted acquisition):
    // Xtrackn refuses it; NuTrackN keeps the part present and says so
    if (format != SpectrumFormat::Ascii && format != SpectrumFormat::Auto && requestedChannels > 0 &&
        static_cast<int>(outData.size()) < requestedChannels && warningMsg) {
        *warningMsg = QString("Spectrum #%1 of %2 is incomplete: the file ends after %3 of its %4 channels. "
                              "The missing channels are set to 0.")
                          .arg(specIdx)
                          .arg(QString::fromStdString(filename))
                          .arg(outData.size())
                          .arg(requestedChannels);
    }

    // Pad with zeros if requestedChannels is explicitly greater than available
    if (requestedChannels > 0 && static_cast<int>(outData.size()) < requestedChannels) {
        outData.resize(requestedChannels, 0.0);
    }

    return true;
}

//==============================================================================
// QSpectrumPlotPreview Implementation
//==============================================================================
QSpectrumPlotPreview::QSpectrumPlotPreview(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(220);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void QSpectrumPlotPreview::setSpectra(const std::vector<double> &primary, int primaryIdx,
                                      const std::vector<double> &secondary, int secondaryIdx)
{
    m_primaryData = primary;
    m_primaryIndex = primaryIdx;
    m_secondaryData = secondary;
    m_secondaryIndex = secondaryIdx;
    update();
}

void QSpectrumPlotPreview::clear()
{
    m_primaryData.clear();
    m_secondaryData.clear();
    update();
}

void QSpectrumPlotPreview::drawSinglePlot(QPainter &painter, const QRect &rect,
                                          const std::vector<double> &data, int specIdx,
                                          const QColor &lineColor, const QColor &fillColor)
{
    if (data.empty()) {
        painter.setPen(QColor("#777e8c"));
        painter.drawText(rect, Qt::AlignCenter, tr("No data"));
        return;
    }

    const int leftPad = 52;
    const int rightPad = 12;
    const int topPad = 20;
    const int botPad = 16;

    QRect plotArea(rect.left() + leftPad, rect.top() + topPad,
                   rect.width() - leftPad - rightPad,
                   rect.height() - topPad - botPad);

    if (plotArea.width() <= 10 || plotArea.height() <= 10) return;

    // Fill background of plot canvas
    painter.fillRect(plotArea, QColor("#111317"));
    painter.setPen(QPen(QColor("#2c313d"), 1));
    painter.drawRect(plotArea);

    double maxVal = 1.0;
    for (double v : data) {
        if (v > maxVal) maxVal = v;
    }

    // Grid lines (horizontal divisions)
    painter.setPen(QPen(QColor("#1c2028"), 1, Qt::DotLine));
    for (int g = 1; g <= 3; ++g) {
        int y = plotArea.bottom() - (plotArea.height() * g / 4);
        painter.drawLine(plotArea.left(), y, plotArea.right(), y);
    }

    const int plotW = plotArea.width();
    const int nCh = static_cast<int>(data.size());

    QPolygonF fillPoly;
    fillPoly << QPointF(plotArea.left(), plotArea.bottom());

    QPolygonF linePoly;
    for (int px = 0; px < plotW; ++px) {
        int chStart = static_cast<int>(static_cast<int64_t>(px) * nCh / plotW);
        int chEnd = static_cast<int>(static_cast<int64_t>(px + 1) * nCh / plotW);
        if (chEnd <= chStart) chEnd = chStart + 1;
        if (chEnd > nCh) chEnd = nCh;

        double cMin = data[chStart];
        double cMax = data[chStart];
        for (int c = chStart + 1; c < chEnd; ++c) {
            if (data[c] < cMin) cMin = data[c];
            if (data[c] > cMax) cMax = data[c];
        }

        double yTop = plotArea.bottom() - (cMax / maxVal) * (plotArea.height() - 2);
        double yBot = plotArea.bottom() - (cMin / maxVal) * (plotArea.height() - 2);
        double screenX = plotArea.left() + px;

        linePoly << QPointF(screenX, yTop);
        if (std::abs(yBot - yTop) > 1.0) {
            linePoly << QPointF(screenX, yBot);
        }
    }

    for (int i = 0; i < linePoly.size(); ++i) {
        fillPoly << linePoly[i];
    }
    fillPoly << QPointF(plotArea.right(), plotArea.bottom());

    // Shaded fill under curve
    QLinearGradient grad(0, plotArea.top(), 0, plotArea.bottom());
    grad.setColorAt(0.0, fillColor);
    grad.setColorAt(1.0, QColor(fillColor.red(), fillColor.green(), fillColor.blue(), 8));
    painter.setBrush(grad);
    painter.setPen(Qt::NoPen);
    painter.drawPolygon(fillPoly);

    // Outline curve
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(lineColor, 1.2));
    painter.drawPolyline(linePoly);

    // Badges & Readouts
    QFont badgeFont = painter.font();
    badgeFont.setPointSize(9);
    badgeFont.setBold(true);
    painter.setFont(badgeFont);

    // Spec badge (top-left)
    painter.setPen(lineColor);
    QString badge = QString("Spectrum #%1 (%2 ch)").arg(specIdx).arg(nCh);
    painter.drawText(plotArea.left() + 6, rect.top() + 15, badge);

    // Max counts (top-right)
    QFont infoFont = painter.font();
    infoFont.setBold(false);
    infoFont.setPointSize(8);
    painter.setFont(infoFont);
    painter.setPen(QColor("#9da4b0"));
    QString maxStr = QString("Max: %1 cts").arg(QLocale().toString(static_cast<long long>(std::round(maxVal))));
    painter.drawText(plotArea.right() - painter.fontMetrics().horizontalAdvance(maxStr) - 6, rect.top() + 15, maxStr);

    // Channel range labels (bottom)
    painter.drawText(plotArea.left(), rect.bottom() - 2, "Ch 0");
    QString endStr = QString("Ch %1").arg(nCh - 1);
    painter.drawText(plotArea.right() - painter.fontMetrics().horizontalAdvance(endStr), rect.bottom() - 2, endStr);

    // Y axis labels (left)
    painter.drawText(rect.left() + 2, plotArea.top() + 10, QString::number(static_cast<long long>(std::round(maxVal))));
    painter.drawText(rect.left() + 2, plotArea.bottom(), "0");
}

void QSpectrumPlotPreview::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);

    painter.fillRect(rect(), Design::getGraphBackgroundColor());
    painter.setPen(QPen(Design::getDialogBackgroundColor().lighter(130), 1));
    painter.drawRect(rect().adjusted(0, 0, -1, -1));

    if (m_primaryData.empty()) {
        painter.setPen(Design::getDialogTextColor());
        painter.drawText(rect(), Qt::AlignCenter, tr("No spectrum data loaded for preview."));
        return;
    }

    QColor specCol = Design::getSpectrumColor();
    QColor specFill = specCol;
    specFill.setAlpha(45);

    if (m_secondaryData.empty()) {
        drawSinglePlot(painter, rect(), m_primaryData, m_primaryIndex,
                       specCol, specFill);
    } else {
        const int midY = rect().height() / 2;
        QRect topRect(rect().left(), rect().top(), rect().width(), midY - 1);
        QRect botRect(rect().left(), rect().top() + midY + 1, rect().width(), rect().height() - midY - 1);

        drawSinglePlot(painter, topRect, m_primaryData, m_primaryIndex,
                       specCol, specFill);
        drawSinglePlot(painter, botRect, m_secondaryData, m_secondaryIndex,
                       Design::getDialogAccentColor(), QColor(Design::getDialogAccentColor().red(), Design::getDialogAccentColor().green(), Design::getDialogAccentColor().blue(), 45));

        // Draw separator
        painter.setPen(QPen(Design::getDialogBackgroundColor().lighter(140), 1));
        painter.drawLine(rect().left() + 8, rect().top() + midY, rect().right() - 8, rect().top() + midY);
    }
}

//==============================================================================
// SpectrumImportDialog Implementation
//==============================================================================
SpectrumImportDialog::SpectrumImportDialog(const QString &filePath, QWidget *parent)
    : QDialog(parent),
      m_filePath(filePath),
      m_plotPreview(nullptr)
{
    setWindowTitle(tr("Open Spectrum - Format & Length"));
    setMinimumWidth(680);
    resize(720, 620);
    setFont(Design::getDialogFont());
    setStyleSheet(Design::getDialogStyleSheet());

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(14);
    mainLayout->setContentsMargins(18, 18, 18, 18);

    // 1. File Info Card
    QFileInfo fi(filePath);
    m_lblFile = new QLabel(QString("<b>File:</b> %1 (%2 bytes)")
                               .arg(fi.fileName())
                               .arg(QLocale().toString(static_cast<qulonglong>(fi.size()))), this);
    mainLayout->addWidget(m_lblFile);

    // 2. Auto-Detection Banner
    m_detected = AutoDetectSpectrumFile(filePath.toStdString());

    if (m_detected.fileSize == 0) {
        CommandPrompt::logError(
            "Spectrum",
            QString("Cannot inspect '%1': %2").arg(fi.fileName(), m_detected.confidenceReason));
    } else {
        CommandPrompt::logDebug(
            "Spectrum",
            QString("Inspecting '%1' (%2 bytes) - Auto-Detected: %3")
                .arg(fi.fileName())
                .arg(m_detected.fileSize)
                .arg(m_detected.confidenceReason));
    }

    const QString autoDetectTooltip = tr(
        "The detected parameters (data format, channel length, and spectrum count) are educated guesses "
        "based on file-size and byte-pattern heuristics.\n"
        "Always double-check them using the Live Data Preview and your knowledge of your data before loading.");

    m_lblDetectedBanner = new QLabel(this);
    m_lblDetectedBanner->setStyleSheet(
        QString("border: 1px solid %1; border-radius: 5px; padding: 8px 12px; font-weight: bold; color: %1;")
            .arg(Design::getDialogAccentColor().name())
    );
    m_lblDetectedBanner->setText(QString("Auto-Detected: %1").arg(m_detected.confidenceReason));
    m_lblDetectedBanner->setToolTip(autoDetectTooltip);
    mainLayout->addWidget(m_lblDetectedBanner);

    // 3. Settings GroupBox
    QGroupBox *settingsGroup = new QGroupBox(tr("Spectrum Configuration"), this);
    QGridLayout *settingsLayout = new QGridLayout(settingsGroup);
    settingsLayout->setSpacing(10);
    settingsLayout->setContentsMargins(14, 16, 14, 14);

    // Format selection
    QLabel *lblFormat = new QLabel(tr("Data Format:"), settingsGroup);
    lblFormat->setToolTip(autoDetectTooltip);
    m_comboFormat = new QComboBox(settingsGroup);
    m_comboFormat->setToolTip(autoDetectTooltip);
    m_comboFormat->addItem(tr("32-bit Integer (Long, signed, GASPware L)"), static_cast<int>(SpectrumFormat::LongInt32));
    m_comboFormat->addItem(tr("16-bit Integer (Short, unsigned, GASPware U)"), static_cast<int>(SpectrumFormat::ShortInt16));
    m_comboFormat->addItem(tr("16-bit Integer (Short, signed, GASPware I)"), static_cast<int>(SpectrumFormat::SignedShortInt16));
    m_comboFormat->addItem(tr("ASCII Text (Whitespace/Column)"), static_cast<int>(SpectrumFormat::Ascii));
    m_comboFormat->addItem(tr("32-bit Float (Real / IEEE-754)"), static_cast<int>(SpectrumFormat::Float32));
    m_comboFormat->addItem(tr("64-bit Double (Float / IEEE-754)"), static_cast<int>(SpectrumFormat::Double64));

    // Pre-select guessed format
    int formatIdx = m_comboFormat->findData(static_cast<int>(m_detected.guessedFormat));
    if (formatIdx >= 0) {
        m_comboFormat->setCurrentIndex(formatIdx);
    }

    settingsLayout->addWidget(lblFormat, 0, 0);
    settingsLayout->addWidget(m_comboFormat, 0, 1);

    // Length selection
    QLabel *lblLength = new QLabel(tr("Channels (Length):"), settingsGroup);
    lblLength->setToolTip(autoDetectTooltip);
    m_comboLength = new QComboBox(settingsGroup);
    m_comboLength->setToolTip(autoDetectTooltip);
    m_comboLength->addItem(tr("1024 channels (1k)"), 1024);
    m_comboLength->addItem(tr("2048 channels (2k)"), 2048);
    m_comboLength->addItem(tr("4096 channels (4k)"), 4096);
    m_comboLength->addItem(tr("8192 channels (8k)"), 8192);
    m_comboLength->addItem(tr("10240 channels (10k)"), 10240);
    m_comboLength->addItem(tr("16384 channels (16k)"), 16384);
    m_comboLength->addItem(tr("32768 channels (32k)"), 32768);
    m_comboLength->addItem(tr("65536 channels (64k)"), 65536);
    m_comboLength->addItem(tr("All Channels in File"), -1);
    m_comboLength->addItem(tr("Custom..."), 0);

    // Custom length spinbox
    m_spinCustomLength = new QSpinBox(settingsGroup);
    m_spinCustomLength->setRange(16, 1048576);
    m_spinCustomLength->setValue(m_detected.guessedLength);
    m_spinCustomLength->setToolTip(autoDetectTooltip);
    m_spinCustomLength->setVisible(false);

    // Pre-select guessed length
    int lenIdx = m_comboLength->findData(m_detected.guessedLength);
    if (lenIdx >= 0) {
        m_comboLength->setCurrentIndex(lenIdx);
    } else {
        // Select custom
        int customIdx = m_comboLength->findData(0);
        m_comboLength->setCurrentIndex(customIdx);
        m_spinCustomLength->setVisible(true);
        m_spinCustomLength->setValue(m_detected.guessedLength);
    }

    settingsLayout->addWidget(lblLength, 1, 0);
    settingsLayout->addWidget(m_comboLength, 1, 1);
    settingsLayout->addWidget(m_spinCustomLength, 2, 1);

    // Multi-Spectrum Selection row
    m_specIndexContainer = new QWidget(settingsGroup);
    QHBoxLayout *specIndexLayout = new QHBoxLayout(m_specIndexContainer);
    specIndexLayout->setContentsMargins(0, 0, 0, 0);
    specIndexLayout->setSpacing(6);

    m_lblSpectrumIndex = new QLabel(tr("Spectrum Index:"), settingsGroup);

    m_spinSpectrumIndex = new QSpinBox(m_specIndexContainer);
    m_spinSpectrumIndex->setRange(0, 0);
    m_spinSpectrumIndex->setValue(0);
    m_spinSpectrumIndex->setPrefix("# ");
    m_spinSpectrumIndex->setFixedWidth(90);

    m_lblSpectrumCount = new QLabel(m_specIndexContainer);
    m_lblSpectrumCount->setStyleSheet("font-style: italic;");

    specIndexLayout->addWidget(m_spinSpectrumIndex);
    specIndexLayout->addWidget(m_lblSpectrumCount);
    specIndexLayout->addStretch(1);

    settingsLayout->addWidget(m_lblSpectrumIndex, 3, 0);
    settingsLayout->addWidget(m_specIndexContainer, 3, 1);

    mainLayout->addWidget(settingsGroup);

    // 4. Live Data Preview Box
    QGroupBox *previewGroup = new QGroupBox(tr("Live Data Preview"), this);
    QVBoxLayout *prevLayout = new QVBoxLayout(previewGroup);
    prevLayout->setSpacing(8);
    prevLayout->setContentsMargins(14, 16, 14, 14);

    m_lblPreviewSummary = new QLabel(previewGroup);
    m_lblPreviewSummary->setStyleSheet(QString("font-weight: bold; color: %1;").arg(Design::getDialogAccentColor().name()));

    m_plotPreview = new QSpectrumPlotPreview(previewGroup);

    prevLayout->addWidget(m_lblPreviewSummary);
    prevLayout->addWidget(m_plotPreview);
    mainLayout->addWidget(previewGroup);

    // 5. Dialog Buttons
    QHBoxLayout *btnLayout = new QHBoxLayout();
    btnLayout->addStretch(1);

    const QFont dlgFont = Design::getDialogFont();
    m_btnCancel = new QPushButton(tr("Cancel"), this);
    m_btnCancel->setFont(dlgFont);
    connect(m_btnCancel, &QPushButton::clicked, this, &QDialog::reject);

    m_btnLoad = new QPushButton(tr("Load Spectrum"), this);
    m_btnLoad->setFont(dlgFont);
    m_btnLoad->setAutoDefault(false);
    m_btnLoad->setDefault(false);
    connect(m_btnLoad, &QPushButton::clicked, this, &QDialog::accept);

    btnLayout->addWidget(m_btnCancel);
    btnLayout->addWidget(m_btnLoad);
    mainLayout->addLayout(btnLayout);

    // Connect change signals for live update
    connect(m_comboFormat, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SpectrumImportDialog::onFormatOrLengthChanged);
    connect(m_comboLength, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &SpectrumImportDialog::onFormatOrLengthChanged);
    connect(m_spinCustomLength, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &SpectrumImportDialog::onFormatOrLengthChanged);

    connect(m_spinSpectrumIndex, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &SpectrumImportDialog::onSpectrumIndexChanged);

    // Initial setup
    recalculateSpectraCount();
    updatePreview();
}

SpectrumFormat SpectrumImportDialog::getSelectedFormat() const
{
    return static_cast<SpectrumFormat>(m_comboFormat->currentData().toInt());
}

int SpectrumImportDialog::getSelectedLength() const
{
    int val = m_comboLength->currentData().toInt();
    if (val == 0) {
        return m_spinCustomLength->value();
    }
    return val;
}

int SpectrumImportDialog::getSelectedSpectrumIndex() const
{
    return m_spinSpectrumIndex ? m_spinSpectrumIndex->value() : 0;
}

void SpectrumImportDialog::recalculateSpectraCount()
{
    const int len = getSelectedLength();
    const SpectrumFormat fmt = getSelectedFormat();

    int totalChannelsForFormat = m_detected.totalChannelsFound;
    if (m_detected.fileSize > 0) {
        switch (fmt) {
            case SpectrumFormat::ShortInt16:
            case SpectrumFormat::SignedShortInt16:
                totalChannelsForFormat = static_cast<int>(m_detected.fileSize / sizeof(uint16_t));
                break;
            case SpectrumFormat::LongInt32:
            case SpectrumFormat::Float32:
                totalChannelsForFormat = static_cast<int>(m_detected.fileSize / sizeof(uint32_t));
                break;
            case SpectrumFormat::Double64:
                totalChannelsForFormat = static_cast<int>(m_detected.fileSize / sizeof(double));
                break;
            case SpectrumFormat::Ascii:
            case SpectrumFormat::Auto:
                if (m_detected.guessedFormat != SpectrumFormat::Ascii || totalChannelsForFormat <= 0) {
                    std::ifstream asciiFile(m_filePath.toStdString());
                    std::string line;
                    int countTokens = 0;
                    double val = 0.0;
                    while (std::getline(asciiFile, line)) {
                        if (line.empty()) continue;
                        std::size_t firstPos = line.find_first_not_of(" \t\r\n");
                        if (firstPos == std::string::npos) continue;
                        char first = line[firstPos];
                        if (first == '#' || first == '!' || first == ';' || first == '$') continue;
                        std::istringstream iss(line);
                        while (iss >> val) {
                            countTokens++;
                        }
                    }
                    totalChannelsForFormat = countTokens;
                }
                break;
        }
    }

    if (len <= 0 || totalChannelsForFormat <= 0) {
        m_totalSpectra = 1;
    } else {
        m_totalSpectra = std::max(1, totalChannelsForFormat / len);
    }

    const bool hasMultiple = (m_totalSpectra > 1);
    m_lblSpectrumIndex->setVisible(hasMultiple);
    m_specIndexContainer->setVisible(hasMultiple);

    m_spinSpectrumIndex->blockSignals(true);
    m_spinSpectrumIndex->setRange(0, m_totalSpectra - 1);
    if (m_spinSpectrumIndex->value() >= m_totalSpectra) {
        m_spinSpectrumIndex->setValue(0);
    }
    m_spinSpectrumIndex->blockSignals(false);

    const int currentIdx = m_spinSpectrumIndex->value();
    m_lblSpectrumCount->setText(QString(tr("(Spectrum %1 of %2)"))
                                    .arg(currentIdx + 1)
                                    .arg(m_totalSpectra));
}

void SpectrumImportDialog::onFormatOrLengthChanged()
{
    int val = m_comboLength->currentData().toInt();
    m_spinCustomLength->setVisible(val == 0);
    recalculateSpectraCount();
    updatePreview();
}

void SpectrumImportDialog::onSpectrumIndexChanged(int index)
{
    m_lblSpectrumCount->setText(QString(tr("(Spectrum %1 of %2)"))
                                    .arg(index + 1)
                                    .arg(m_totalSpectra));
    updatePreview();
}

void SpectrumImportDialog::updatePreview()
{
    SpectrumFormat fmt = getSelectedFormat();
    int len = getSelectedLength();
    int specIdx = getSelectedSpectrumIndex();

    QString err, warn;
    bool ok = ReadSpectrumData(m_filePath.toStdString(), fmt, len, specIdx, m_loadedData, &err, &warn);

    if (!ok || m_loadedData.empty()) {
        m_lblPreviewSummary->setText(tr("⚠️ Failed to parse spectrum with chosen settings"));
        CommandPrompt::logError(
            "Spectrum",
            QString("Preview failed for '%1' (format: %2, length: %3, index: #%4): %5")
                .arg(QFileInfo(m_filePath).fileName(), spectrumFormatToString(fmt))
                .arg(len)
                .arg(specIdx)
                .arg(err.isEmpty() ? "No readable numeric data" : err));
        if (m_plotPreview) m_plotPreview->clear();
        m_btnLoad->setEnabled(false);
        return;
    }

    m_btnLoad->setEnabled(true);

    double maxCount = 0.0;
    double totalArea = 0.0;
    for (double val : m_loadedData) {
        if (val > maxCount) maxCount = val;
        totalArea += val;
    }

    if (m_totalSpectra > 1) {
        int secIdx = (specIdx + 1 < m_totalSpectra) ? specIdx + 1 : specIdx - 1;
        ReadSpectrumData(m_filePath.toStdString(), fmt, len, secIdx, m_secondaryData);

        double secMax = 0.0;
        double secArea = 0.0;
        for (double v : m_secondaryData) {
            if (v > secMax) secMax = v;
            secArea += v;
        }

        m_lblPreviewSummary->setText(
            QString("Spec #%1: Max %2 cts, Total %3  |  Spec #%4: Max %5 cts, Total %6  (%7 spectra in file)")
                .arg(specIdx)
                .arg(QLocale().toString(static_cast<long long>(std::round(maxCount))))
                .arg(QLocale().toString(static_cast<long long>(std::round(totalArea))))
                .arg(secIdx)
                .arg(QLocale().toString(static_cast<long long>(std::round(secMax))))
                .arg(QLocale().toString(static_cast<long long>(std::round(secArea))))
                .arg(m_totalSpectra)
        );

        if (m_plotPreview) {
            m_plotPreview->setSpectra(m_loadedData, specIdx, m_secondaryData, secIdx);
        }
    } else {
        m_lblPreviewSummary->setText(
            QString("Channels: %1 | Max Peak: %2 cts | Total Counts: %3")
                .arg(QLocale().toString(static_cast<int>(m_loadedData.size())))
                .arg(QLocale().toString(static_cast<long long>(std::round(maxCount))))
                .arg(QLocale().toString(static_cast<long long>(std::round(totalArea))))
        );
        m_secondaryData.clear();
        if (m_plotPreview) {
            m_plotPreview->setSpectra(m_loadedData, specIdx);
        }
    }

    if (!warn.isEmpty()) {
        m_lblPreviewSummary->setText(m_lblPreviewSummary->text() + "\n⚠️ " + warn);
        CommandPrompt::logWarning("Spectrum", warn, "import_incomplete");
    }
}

