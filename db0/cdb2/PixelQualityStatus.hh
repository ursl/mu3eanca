#ifndef PIXELQUALITYSTATUS_h
#define PIXELQUALITYSTATUS_h

#include <sstream>
#include <string>

// ----------------------------------------------------------------------
// Shared by calPixelQualityLM and calPixelQualityLMV2.
// This is a status enum, not a calibration class.
// Unscoped enumerators are inherited, so calPixelQualityLM::Good
// and calPixelQualityLMV2::Good name these values.
// The static functions are found the same way:
// calPixelQualityLM::statusToString and calPixelQualityLMV2::statusToString.
// ----------------------------------------------------------------------
struct PixelQualityStatus {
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
    Masked = 9,
    NoMetadata = 10
  };

  // -- Update this when adding new Status values.
  static std::string statusToString(Status status) {
    switch (status) {
      case ChipNotFound: return "ChipNotFound";
      case Good: return "Good";
      case Noisy: return "Noisy";
      case Suspect: return "Suspect";
      case DeclaredBad: return "DeclaredBad";
      case LVDSErrorLink: return "LVDSErrorLink";
      case LVDSErrorOtherLink: return "LVDSErrorOtherLink";
      case LVDSErrorTopBottomEdge: return "LVDSErrorTopBottomEdge";
      case DeadChip: return "DeadChip";
      case NoHits: return "NoHits";
      case Masked: return "Masked";
      case NoMetadata: return "NoMetadata";
      default: return "Unknown";
    }
  }

  static std::string getStatusDocumentation() {
    const Status allStatuses[] = {
      ChipNotFound,
      Good,
      Noisy,
      Suspect,
      DeclaredBad,
      LVDSErrorLink,
      LVDSErrorOtherLink,
      LVDSErrorTopBottomEdge,
      DeadChip,
      NoHits,
      Masked,
      NoMetadata
    };

    std::stringstream ss;
    bool first = true;
    for (Status s : allStatuses) {
      if (!first) ss << ", ";
      ss << static_cast<int>(s) << "=" << statusToString(s);
      first = false;
    }
    ss << ". M-link=nhit/ovfl";
    return ss.str();
  }
};

#endif
