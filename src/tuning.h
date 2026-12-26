// This file is part of the brlaser printer driver.
//
// Tunable defaults for the 8-bit grayscale halftone path. The values are
// calibrated against printed and scanned test sheets (see measurements/).

#ifndef TUNING_H
#define TUNING_H

namespace tuning {

// Text (sharp) mode: horizontal unsharp amount, tone-curve gamma and threshold.
// Higher gamma = lighter midtones (thinner strokes); lower = darker/bolder.
constexpr double kTextSharpen = 0.5;
constexpr double kTextGamma = 1.0;
constexpr unsigned kTextThreshold = 128;

// Graphics (smooth) mode: tone-curve gamma before error diffusion.
constexpr double kGraphicsGamma = 1.0;

}  // namespace tuning

#endif  // TUNING_H
