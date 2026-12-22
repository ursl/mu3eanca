#ifndef CALFIBREQUALITYV2_h
#define CALFIBREQUALITYV2_h

#include "calAbs.hh"

#include <iostream>
#include <string>
#include <map>

// ----------------------------------------------------------------------
// tile quality class
// ----------------------------------------------------------------------
class calFibreQualityV2 : public calAbs {
public:
  enum Status {
    ChannelNotFound = -1,
    Good = 0,
    Noisy = 1,
    Dead = 2,
    Unlocked = 3,
    HasNoData = 4,
    Unset = 5
  };

  calFibreQualityV2() = default;
  calFibreQualityV2(cdbAbs *db);
  calFibreQualityV2(cdbAbs *db, std::string tag);
  ~calFibreQualityV2();

  // -- direct accessors
  Status getAsicStatus(uint32_t asicID);
  bool   getAsicLock(uint32_t asicID);
  bool   getAsicHasData(uint32_t asicID);
  bool   getAsicMasked(uint32_t asicID);
  int    getAsicQuality(uint32_t asicID);
  double getAsicThreshold(uint32_t asicID);
  double getAsicEfficiency(uint32_t asicID);
  int    getAsicNMaskedCh(uint32_t asicID);
  double getAsicMeanOffset(uint32_t asicID);
  double getAsicSetPe(uint32_t asicID);

  std::string getName() override {return fFibreQualityTag;}
  // 1 = fibrequality_, 2 = fibrequalityv2_. Hash first, schema when the hash has neither name.
  int         fibreQualityPayloadVersion(const std::string& schema, const std::string& hash) const;
  void        calculate(std::string hash) override;

  std::string makeBLOB() override;
  // -- verbosity = <0 (not-good channels), 0 (all channels), >0 (good channels)
  void printBLOB(std::string, int verbosity = 1) override;
  std::string printBLOBString(std::string blob, int verbosity = 0) override;

  void writeCSV(std::string filename);
  void readCSV(std::string filename);
  // detector_status_runXX.json, or a file written by writeJSON.
  void writeJSON(std::string filename);
  void readJSON(std::string filename);

  void        resetIterator() {fMapConstantsIt = fMapConstants.begin();}
  bool        getNextID(uint32_t &ID);

  std::string getSchema() override {return fSchema;}
  size_t      getPayloadSize() const override {return fMapConstants.size();}

private:
  // -- fibrequality_ payload, filled into the V2 constants
  void calculate1(std::string hash);

  std::string fFibreQualityTag{"fibrequalityv2_"};
  std::string fSchema{"ui_id,i_quality,i_lock,i_hasData,i_masked,thr,eff,i_n_masked_ch,mean_offset,set_pe"};

  // -- local and private
  struct constants {
    uint32_t id;
    int quality;
    int lock;
    int hasData;
    int masked;
    double threshold;
    double efficiency;
    int n_masked_ch; 
    double mean_offset;
    double set_pe;
  };

  std::map<uint32_t, constants> fMapConstants;
  std::map<uint32_t, constants>::iterator fMapConstantsIt{fMapConstants.end()};
};

// ----------------------------------------------------------------------
// Stream output operator for Status enum
// ----------------------------------------------------------------------
inline std::ostream& operator<<(std::ostream& os, calFibreQualityV2::Status status) {
  switch (status) {
    case calFibreQualityV2::ChannelNotFound:
      os << "ChannelNotFound";
      break;
    case calFibreQualityV2::Good:
      os << "Good";
      break;
    case calFibreQualityV2::Noisy:
      os << "Noisy";
      break;
    case calFibreQualityV2::Dead:
      os << "Dead";
      break;
      case calFibreQualityV2::Unlocked:
      os << "Unlocked";
      break;
    case calFibreQualityV2::Unset:
      os << "Unset";
      break;
    default:
      os << "Unknown(" << static_cast<int>(status) << ")";
      break;
  }
  return os;
}

#endif
