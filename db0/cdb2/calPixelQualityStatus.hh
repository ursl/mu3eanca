#ifndef CALPIXELQUALITYSTATUS_h
#define CALPIXELQUALITYSTATUS_h

// ----------------------------------------------------------------------
// Shared by calPixelQualityLM and calPixelQualityLMV2.
// Unscoped enumerators are inherited, so calPixelQualityLM::Good
// and calPixelQualityLMV2::Good name these values.
// statusToString() in both classes must list every value.
// ----------------------------------------------------------------------
struct calPixelQualityStatus {
  enum Status {
    ChipNotFound = -1,
    Good = 0,
    Noisy = 1,
    Suspect = 2,
    DeclaredBad = 3,
    LVDSErrorLink = 4,
    LVDSErrorOtherLink = 5,
    LVDSErrorTopBottomEdge = 6,
    DeadChip = 7,
    NoHits = 8,
    Masked = 9
  };
};

#endif
