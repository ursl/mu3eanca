#ifndef CALPIXELQUALITYLMV2_h
#define CALPIXELQUALITYLMV2_h

#include "calAbs.hh"
#include "PixelQualityStatus.hh"

#include <map>
#include <string>
#include <vector>

class calPixelMask;

// ----------------------------------------------------------------------
// Basically as pixelQualityLM, but with more information
// - LVDS error rate per link stored 
// - row overflow stored by itself (and not as inverse in linkM)
// - link matrix and link mask
// - all BIASDACS, VDACS, and a few CONFDACS
// - NOTE: The totGrade and toAGrade are NOT part of the CSV!
// - medianHits and nPixNoHits per link
// ----------------------------------------------------------------------
class calPixelQualityLMV2 : public calAbs, public PixelQualityStatus {
public:
  calPixelQualityLMV2() = default;
  calPixelQualityLMV2(cdbAbs *db);
  calPixelQualityLMV2(cdbAbs *db, std::string tag);
  ~calPixelQualityLMV2();

  // -- direct accessors
  uint32_t id(uint32_t id) {return fMapConstants[id].id;}

  std::string getName() override {return fPixelQualityTag;}
  // 1 = pixelqualitylm_, 2 = pixelqualitylmv2_. Hash first, schema when the hash has neither name.
  int         pixelQualityPayloadVersion(const std::string& schema, const std::string& hash) const;
  void        calculate(std::string hash) override;

  std::string makeBLOB() override;

  void        printBLOB(std::string s, int verbosity = 1) override;
  std::string printBLOBString(std::string blob, int verbosity = 1) override;

  void readCsv(std::string filename); 
  void writeCsv(std::string filename);
  // Overlay totGrade and toAGrade from detector_status_runXX.json onto chips already loaded from CSV.
  void applyDetectorStatusJSON(std::string filename);

  Status getStatus(unsigned int chipid, int icol, int irow);
  Status getColStatus(unsigned int chipid, int icol);
  Status getLinkStatus(unsigned int chipid, int ilink);

  // -- true if all three (or 1) links are "dead"
  bool isChipDead(unsigned int chipid);
  // -- true if all three (or 1) links are "bad"
  bool isChipBad(unsigned int chipid);
  // -- true if all three (or 1) links are "good"
  bool isChipGood(unsigned int chipid);
  // -- true if all three (or 1) links are "notbad"
  bool isChipNotBad(unsigned int chipid);

  // -- true if link is dead (7,8,9,10), i.e. DeadChip, NoHits, Masked, NoMetadata
  bool isLinkDead(unsigned int chipid, unsigned int ilink);
  // -- true if link has non-zero status, i.e. Suspect, DeclaredBad, LVDSErrorLink, LVDSErrorOtherLink, LVDSErrorTopBottomEdge, DeadChip, NoHits, Masked, NoMetaData
  bool isLinkBad(unsigned int chipid, unsigned int ilink);
  // -- As per discussion with LV/NAC/MS on 2026/12/01 
  // -- Contains: Good (0)
  bool isLinkGood(unsigned int chipid, unsigned int ilink);
  // -- As per discussion with LV/NAC/MS on 2026/12/01 
  // -- Contains: Good || Suspect || DeclaredBad || LVDSErrorLink || LVDSErrorOtherLink || LVDSErrorTopBottomEdge
  bool isLinkNotBad(unsigned int chipid, unsigned int ilink);

  // -- this can be queried only per chip
  double getLVDSOverflowRate(unsigned int chipid);
  // -- this can be queried per link
  double getLVDSErrorRate(unsigned int chipid, unsigned int ilink);

  // -- this can be queried per link
  double getMedianHits(unsigned int chipid, unsigned int ilink);
  int getNPixNoHits(unsigned int chipid, unsigned int ilink);

  int getNLinks(unsigned int chipid) const;
  int getCkdivend(unsigned int chipid);
  int getCkdivend2(unsigned int chipid);
  int getToTGrade(unsigned int chipid);
  int getToAGrade(unsigned int chipid);
  void setToTGrade(unsigned int chipid, int grade);
  void setToAGrade(unsigned int chipid, int grade);
  std::string getLinkMask(unsigned int chipid) const;
  std::string getLinkMatrix(unsigned int chipid) const;

  struct constants {
    uint32_t id;
    std::vector<int> linkQual; // PD: size() == 3: 0=A, 1=B, 2=C, size() = 1: 0=M
    std::map<int, char> mcol;
    std::map<int, char> mpixel;
    std::vector<double> lvdsErrorRate;
    double overflowRatio;
    std::string linkMask, linkMatrix;
    uint32_t VNTimerDel, VPTimerDel, VNDAC, VPFoll, VNComp, VNHB, VPComp2, VPPump, VNLVDSDel, VNLVDS,
             VNDcl, VPDcl, VNDelPreEmp, VPDelPreEmp, VNDelDcl, VPDelDcl, VNDelDclMux, VPDelDclMux,
             VNVCO, VPVCO, VNOutPix, VPLoadPix, VNBiasPix, BLResDig, VNPix2, VPDAC, VPComp1, VNDel,
             VNRegC, VNFollPix, VNFBPix, VNPix, ThRes, BLResPix, BiasBlock_on, Bandgap_on,
             SelFast, timerend, ckdivend, ckdivend2,
             vcal, BLPix, ThPix, ThHigh, ThLow, ThHigh2, ThLow2, Baseline, VDAC1, ref_Vss;
    // -- JSON spelling is totGrade and toAGrade. Default 9 matches detector_status unset chips.
    int toTGrade{9};
    int toAGrade{9};
    // -- 3 entries for each link
    std::vector<double> medianHits;
    std::vector<int> nPixNoHits;
  };

  const constants* getChipConstants(uint32_t chipid) const;
  

  int         getNpixWithStatus(unsigned int chipid, Status status, bool isolatedOnly = false);
  int         getNcolWithStatus(unsigned int chipid, Status status);

  bool        getNextID(uint32_t &ID);
  void        resetIterator() {fMapConstantsIt = fMapConstants.begin();}

  void        printPixelQuality(unsigned int chipid, Status desiredStatus = Good);

  std::string getSchema() override {return fSchema;}
  size_t      getPayloadSize() const override {return fMapConstants.size();}

private:
  // linkQual size 3: indices 0,1,2 are A,B,C. Size 1: index 0 is M.
  // ilink keeps the old numbering: 0=A, 1=B, 2=C, 3=M. Returns -1 if that link is absent.
  int linkQualAt(unsigned int chipid, unsigned int ilink) const;

  // -- pixelqualitylm_ payload, filled into the V2 constants
  void calculate1(std::string hash);
  bool schemaHasTotToAGrades(const std::string& schema) const;

  std::string fPixelQualityTag{"pixelqualitylmv2_"};
  std::string fSchema{
    "ui_id"
    ",i_link[ui_qual]"
    ",i_ncol[,i_col,ui_qual]"
    ",i_npix[,i_col,i_row,ui_qual]"
    ",i_nlnk[,lvdserrrate],ovflratio"
    ",s_linkMask,s_linkMatrix"
    ",ui_VNTimerDel,ui_VPTimerDel,ui_VNDAC,ui_VPFoll,ui_VNComp,ui_VNHB,ui_VPComp2,ui_VPPump,ui_VNLVDSDel,ui_VNLVDS"
    ",ui_VNDcl,ui_VPDcl,ui_VNDelPreEmp,ui_VPDelPreEmp,ui_VNDelDcl,ui_VPDelDcl,ui_VNDelDclMux,ui_VPDelDclMux"
    ",ui_VNVCO,ui_VPVCO,ui_VNOutPix,ui_VPLoadPix,ui_NBiasPix,ui_BLResDig,ui_VNPix2,ui_VPDAC,ui_VPComp1,ui_VNDel"
    ",ui_VNRegC,ui_NFollPix,ui_NFBPix,ui_NPix,ui_ThRes,ui_BLResPix,ui_BiasBlock_on,ui_Bandgap_on"
    ",ui_SelFast,ui_timerend,ui_ckdivend,ui_ckdivend2"
    ",ui_vcal,ui_BLPix,ui_ThPix,ui_ThHigh,ui_ThLow,ui_ThHigh2,ui_ThLow2,ui_Baseline,ui_VDAC1,ui_ref_Vss"
    ",ui_totGrade,ui_toAGrade"
    ",i_nlnk[,d_medianHits]"
    ",i_nlnk[,i_nPixNoHits]"
  };

  std::map<uint32_t, constants> fMapConstants;
  std::map<uint32_t, constants>::iterator fMapConstantsIt{fMapConstants.end()};

  calPixelMask *fCalPixelMask;
};

#endif
