#ifndef CALPIXELQUALITYLMV2_h
#define CALPIXELQUALITYLMV2_h

#include "calAbs.hh"

#include <string>
#include <map>

class calPixelMask;

// ----------------------------------------------------------------------
// Basically as pixelQualityLM, but with LVDS error rate per link stored as well.
// ----------------------------------------------------------------------
class calPixelQualityLMV2 : public calAbs {
public:
  calPixelQualityLMV2() = default;
  calPixelQualityLMV2(cdbAbs *db);
  calPixelQualityLMV2(cdbAbs *db, std::string tag);
  ~calPixelQualityLMV2();

  // -- direct accessors
  uint32_t id(uint32_t id) {return fMapConstants[id].id;}

  std::string getName() override {return fPixelQualityTag;}
  void        calculate(std::string hash) override;

  std::string makeBLOB() override;
  // -- these are identical to the code in calPixelQuality (but this does not derive from that)
  std::string makeBLOB(const std::map<unsigned int, std::vector<double>>&) override;
  void printBLOB(std::string s, int verbosity = 1) override;
  std::string printBLOBString(std::string blob, int verbosity = 1) override;

  void readCsv(std::string filename); 
  void writeCsv(std::string filename);

  // -- Updates in implementation required as well!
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
  static std::string statusToString(Status status);
  static std::string getStatusDocumentation();

  Status getStatus(unsigned int chipid, int icol, int irow);
  Status getColStatus(unsigned int chipid, int icol);
  Status getLinkStatus(unsigned int chipid, int ilink);

  // -- true if link is dead (7,8,9), i.e. DeadChip, NoHits, Masked
  bool isLinkDead(unsigned int chipid, int ilink);
  // -- true if all three links are "dead"
  bool isChipDead(unsigned int chipid);

  // -- true if link has non-zero status, i.e. Suspect, DeclaredBad, LVDSErrorLink, LVDSErrorOtherLink, LVDSErrorTopBottomEdge, DeadChip, NoHits, Masked
  bool isLinkBad(unsigned int chipid, int ilink);

  // -- As per discussion with LV/NAC/MS on 2026/12/01 
  // -- Contains: Good (0)
  bool isLinkGood(unsigned int chipid, int ilink);

  // -- As per discussion with LV/NAC/MS on 2026/12/01 
  // -- Contains: Good || Suspect || DeclaredBad || LVDSErrorLink || LVDSErrorOtherLink || LVDSErrorTopBottomEdge
  bool isLinkNotBad(unsigned int chipid, int ilink);

  double getLVDSOverflowRate(unsigned int chipid);

  int getCkdivend(unsigned int chipid);
  int getCkdivend2(unsigned int chipid);

  int         getNpixWithStatus(unsigned int chipid, Status status);
  int         getNcolWithStatus(unsigned int chipid, Status status);

  bool        getNextID(uint32_t &ID);
  void        resetIterator() {fMapConstantsIt = fMapConstants.begin();}

  void        printPixelQuality(unsigned int chipid, Status desiredStatus = Good);

  std::string getSchema() override {return fSchema;}
  size_t      getPayloadSize() const override {return fMapConstants.size();}

private:
  std::string fPixelQualityTag{"pixelqualitylmv2_"};
  std::string fSchema{"ui_id,ui_ckdivend,ui_ckdivend2,ui_linkA,ui_linkB,ui_linkC,ui_linkM,i_ncol[,i_col,ui_qual],i_npix[,i_col,i_row,ui_qual],i_nlnk[,lvdserrrate]"};

  // -- local and private
  struct constants {
    uint32_t id;
    uint32_t ckdivend, ckdivend2;
    uint32_t linkA, linkB, linkC, linkM;
    std::map<int, char> mcol;
    std::map<int, char> mpixel;
    double lvdserrrateA, lvdserrrateB, lvdserrrateC, lvdserrrateM;
  };

  std::map<uint32_t, constants> fMapConstants;
  std::map<uint32_t, constants>::iterator fMapConstantsIt{fMapConstants.end()};

  calPixelMask *fCalPixelMask;
};

#endif
