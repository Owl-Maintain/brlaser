// This file is part of the brlaser printer driver.
//
// Tunable defaults for the 8-bit grayscale halftone path. The values are
// calibrated against printed and scanned test sheets (see measurements/).

#ifndef TUNING_H
#define TUNING_H

namespace tuning {

// Text (sharp) mode: horizontal unsharp amount, tone-curve gamma and threshold.
// Higher gamma = lighter midtones (thinner strokes); lower = darker/bolder.
// Calibration round 1 (v1, gamma 1.0): crisp edges but ~5% lighter than the
// Brother baseline (mean darkness 27.6 vs 29.1, dark pixels 9.5% vs 10.2%),
// most visible in Sans 8/10/12 pt. Round 2: gamma 0.9 to restore stroke weight.
constexpr double kTextSharpen = 0.5;
constexpr double kTextGamma = 0.9;
constexpr unsigned kTextThreshold = 128;

// Graphics (smooth) mode: tone-curve gamma before error diffusion.
constexpr double kGraphicsGamma = 1.0;

// Smooth gradients mode: dot-gain compensation gamma applied before the
// clustered-dot screen (higher = lighter midtones). Initial value 1.3 from
// prior art; calibrated 2026-12-26 on the DCP-1610W from ramp-g13 scans
// (measured mean abs error 7.9 points at 1.3; fitted 1.40).
constexpr double kSmoothGamma = 1.40;

}  // namespace tuning

#endif  // TUNING_H
