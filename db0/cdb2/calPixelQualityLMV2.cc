#include "cdbUtil.hh"

#include <iomanip>
#include <iostream>
#include <fstream>
#include <sstream>
#include "calPixelQualityLMV2.hh"
#include "calPixelQualityLM.hh"
#include "calPixelMask.hh"
#include "Mu3eConditions.hh"

#include <nlohmann/json.hpp>


using namespace std;
using json = nlohmann::ordered_json;

// ----------------------------------------------------------------------
calPixelQualityLMV2::calPixelQualityLMV2(cdbAbs *db) : calAbs(db) {
  fCalPixelMask = 0; 
}


// ----------------------------------------------------------------------
int calPixelQualityLMV2::linkQualAt(unsigned int chipid, unsigned int ilink) const {
  const vector<int>& q = fMapConstants.at(chipid).linkQual;
  if (q.size() == 3 && ilink < q.size()) return q[ilink];
  // -- for M-link ignore ilink!
  if (q.size() == 1) return q[0];
  return -1;
}


// ----------------------------------------------------------------------
const calPixelQualityLMV2::constants* calPixelQualityLMV2::getChipConstants(uint32_t chipid) const {
  auto it = fMapConstants.find(chipid);
  if (it == fMapConstants.end()) return nullptr;
  return &it->second;
}

// ----------------------------------------------------------------------
string calPixelQualityLMV2::getLinkMask(unsigned int chipid) const {
  return fMapConstants.at(chipid).linkMask;
}


// ----------------------------------------------------------------------
int calPixelQualityLMV2::getNLinks(unsigned int chipid) const {
  return fMapConstants.at(chipid).linkQual.size();
}


// ----------------------------------------------------------------------
string calPixelQualityLMV2::getLinkMatrix(unsigned int chipid) const {
  return fMapConstants.at(chipid).linkMatrix;
}

// ----------------------------------------------------------------------
bool calPixelQualityLMV2::getNextID(uint32_t &ID) {
  if (fMapConstantsIt == fMapConstants.end()) {
    // -- reset
    ID = 999999;
    fMapConstantsIt = fMapConstants.begin();
    return false;
  } else {
    ID = fMapConstantsIt->first;
    fMapConstantsIt++;
  }
  return true;
}


// ----------------------------------------------------------------------
calPixelQualityLMV2::calPixelQualityLMV2(cdbAbs *db, string tag) : calAbs(db, tag) {
  if (0) cout << "calPixelQualityLM created and registered with tag ->" << fTag << "<-"
       << endl;
  fCalPixelMask = 0; 
}


// ----------------------------------------------------------------------
calPixelQualityLMV2::~calPixelQualityLMV2() {
  for (auto it: fMapConstants) it.second.mpixel.clear();
  fMapConstants.clear();
  //cout << "this is the end of calPixelQualityLM with tag ->" << fTag << "<-" << endl;
}


// ----------------------------------------------------------------------
// "pixelqualitylm_" does not occur inside "pixelqualitylmv2_" (the next character is "v").
int calPixelQualityLMV2::pixelQualityPayloadVersion(const string& schema, const string& hash) const {
  if (string::npos != hash.find("pixelqualitylmv2_")) return 2;
  if (string::npos != hash.find("pixelqualitylm_")) return 1;
  if (string::npos != schema.find("ui_linkA")) return 1;
  if (string::npos != schema.find("i_link[")) return 2;
  return 2;
}


// ----------------------------------------------------------------------
bool calPixelQualityLMV2::schemaHasTotToAGrades(const string& schema) const {
  return string::npos != schema.find("totGrade");
}


// ----------------------------------------------------------------------
void calPixelQualityLMV2::calculate(string hash) {
  const payload& pl = fTagIOVPayloadMap[hash];
  int version = pixelQualityPayloadVersion(pl.fSchema, hash);
  if (fVerbose) cout << "calPixelQualityLMV2::calculate() with "
                     << "fHash ->" << hash << "<- version " << version << endl;
  if (version == 1) {
    calculate1(hash);
    return;
  }

  fMapConstants.clear();
  string spl = pl.fBLOB;

  std::vector<char> buffer(spl.begin(), spl.end());
  std::vector<char>::iterator ibuffer = buffer.begin();

  unsigned int header = blob2UnsignedInt(getData(ibuffer));
  if (fVerbose) cout << " header: " << hex << header << dec;

  int npix(0), ncol(0);
  while (ibuffer != buffer.end()) {
    constants a{};
    a.id = blob2UnsignedInt(getData(ibuffer));

    // i_link[ui_qual]: 3 entries are A,B,C; 1 entry is M
    int nLinkQual = blob2Int(getData(ibuffer));
    a.linkQual.clear();
    for (int i = 0; i < nLinkQual; ++i) {
      a.linkQual.push_back(static_cast<int>(blob2UnsignedInt(getData(ibuffer))));
    }

    // -- get number of column entries
    ncol = blob2Int(getData(ibuffer));
    if (ncol > 0) { 
      for (int i = 0; i < ncol; ++i) {
        int icol            = blob2Int(getData(ibuffer));
        unsigned int iqual  = blob2UnsignedInt(getData(ibuffer));
        a.mcol.insert({ icol, static_cast<char>(iqual) });
      }
    }

    // -- get number of pixel entries
    npix = blob2Int(getData(ibuffer));
    if (npix > 0) { 
      for (int i = 0; i < npix; ++i) {
        int icol            = blob2Int(getData(ibuffer));
        int irow            = blob2Int(getData(ibuffer));
        unsigned int iqual = blob2UnsignedInt(getData(ibuffer));
        int idx = icol*250 + irow;
        a.mpixel.insert({ idx, static_cast<char>(iqual) });
      }
    }

    // i_nlnk[,lvdserrrate]. Size 1 is the M rate; size 3 is A,B,C.
    int nlink = blob2Int(getData(ibuffer));
    a.lvdsErrorRate.clear();
    a.lvdsErrorRate.reserve(nlink);
    for (int i = 0; i < nlink; ++i) {
      a.lvdsErrorRate.push_back(blob2Double(getData(ibuffer)));
    }

    a.overflowRatio = blob2Double(getData(ibuffer));
    // -- get link mask
    a.linkMask = getStringData(ibuffer);
    // -- get link matrix
    a.linkMatrix = getStringData(ibuffer);

    // -- Now all BIASDACS, VDACS, and CONFDACS
    a.VNTimerDel = blob2UnsignedInt(getData(ibuffer));
    a.VPTimerDel = blob2UnsignedInt(getData(ibuffer));
    a.VNDAC = blob2UnsignedInt(getData(ibuffer));
    a.VPFoll = blob2UnsignedInt(getData(ibuffer));
    a.VNComp = blob2UnsignedInt(getData(ibuffer));
    a.VNHB = blob2UnsignedInt(getData(ibuffer));
    a.VPComp2 = blob2UnsignedInt(getData(ibuffer));
    a.VPPump = blob2UnsignedInt(getData(ibuffer));
    a.VNLVDSDel = blob2UnsignedInt(getData(ibuffer));
    a.VNLVDS = blob2UnsignedInt(getData(ibuffer));
    a.VNDcl = blob2UnsignedInt(getData(ibuffer));
    a.VPDcl = blob2UnsignedInt(getData(ibuffer));
    a.VNDelPreEmp = blob2UnsignedInt(getData(ibuffer));
    a.VPDelPreEmp = blob2UnsignedInt(getData(ibuffer));
    a.VNDelDcl = blob2UnsignedInt(getData(ibuffer));
    a.VPDelDcl = blob2UnsignedInt(getData(ibuffer));
    a.VNDelDclMux = blob2UnsignedInt(getData(ibuffer));
    a.VPDelDclMux = blob2UnsignedInt(getData(ibuffer));
    a.VNVCO = blob2UnsignedInt(getData(ibuffer));
    a.VPVCO = blob2UnsignedInt(getData(ibuffer));
    a.VNOutPix = blob2UnsignedInt(getData(ibuffer));
    a.VPLoadPix = blob2UnsignedInt(getData(ibuffer));
    a.VNBiasPix = blob2UnsignedInt(getData(ibuffer));
    a.BLResDig = blob2UnsignedInt(getData(ibuffer));
    a.VNPix2 = blob2UnsignedInt(getData(ibuffer));
    a.VPDAC = blob2UnsignedInt(getData(ibuffer));
    a.VPComp1 = blob2UnsignedInt(getData(ibuffer));
    a.VNDel = blob2UnsignedInt(getData(ibuffer));
    a.VNRegC = blob2UnsignedInt(getData(ibuffer));
    a.VNFollPix = blob2UnsignedInt(getData(ibuffer));
    a.VNFBPix = blob2UnsignedInt(getData(ibuffer));
    a.VNPix = blob2UnsignedInt(getData(ibuffer));
    a.ThRes = blob2UnsignedInt(getData(ibuffer));
    a.BLResPix = blob2UnsignedInt(getData(ibuffer));
    a.BiasBlock_on = blob2UnsignedInt(getData(ibuffer));
    a.Bandgap_on = blob2UnsignedInt(getData(ibuffer));

    a.SelFast = blob2UnsignedInt(getData(ibuffer));
    a.timerend = blob2UnsignedInt(getData(ibuffer));
    a.ckdivend = blob2UnsignedInt(getData(ibuffer));
    a.ckdivend2 = blob2UnsignedInt(getData(ibuffer));
    a.vcal = blob2UnsignedInt(getData(ibuffer));
    a.BLPix = blob2UnsignedInt(getData(ibuffer));
    a.ThPix = blob2UnsignedInt(getData(ibuffer));
    a.ThHigh = blob2UnsignedInt(getData(ibuffer));
    a.ThLow = blob2UnsignedInt(getData(ibuffer));
    a.ThHigh2 = blob2UnsignedInt(getData(ibuffer));
    a.ThLow2 = blob2UnsignedInt(getData(ibuffer));
    a.Baseline = blob2UnsignedInt(getData(ibuffer));
    a.VDAC1 = blob2UnsignedInt(getData(ibuffer));
    a.ref_Vss = blob2UnsignedInt(getData(ibuffer));
    a.toTGrade = static_cast<int>(blob2UnsignedInt(getData(ibuffer)));
    a.toAGrade = static_cast<int>(blob2UnsignedInt(getData(ibuffer)));
    int nMed = blob2Int(getData(ibuffer));
    a.medianHits.clear();
    a.medianHits.reserve(nMed);
    for (int i = 0; i < nMed; ++i) {
      a.medianHits.push_back(blob2Double(getData(ibuffer)));
    }
    int nNoHits = blob2Int(getData(ibuffer));
    a.nPixNoHits.clear();
    a.nPixNoHits.reserve(nNoHits);
    for (int i = 0; i < nNoHits; ++i) {
      a.nPixNoHits.push_back(blob2Int(getData(ibuffer)));
    }

    // -- insert
    fMapConstants.insert(make_pair(a.id, a));
  }
  if (fVerbose) cout << " inserted " << fMapConstants.size() << " constants" << endl;

  // -- set iterator over all constants to the start of the map
  fMapConstantsIt = fMapConstants.begin();

  // -- get the pixel mask
  fCalPixelMask = dynamic_cast<calPixelMask*>(Mu3eConditions::instance()->getCalibration("pixelmask"));
  if (fCalPixelMask) {
    if (fVerbose) cout << "calPixelQualityLM::calculate> found pixel mask with hash ->" << fCalPixelMask->getHash() << "<-" << endl;
  } else {
    if (fVerbose) cout << "calPixelQualityLM::calculate> did not find pixel mask information" << endl;
    fCalPixelMask = 0; 
  }
}


// ----------------------------------------------------------------------
void calPixelQualityLMV2::calculate1(string hash) {
  if (fVerbose) cout << "calPixelQualityLMV2::calculate1() with "
                     << "fHash ->" << hash << "<-" << endl;
  fMapConstants.clear();
  string spl = fTagIOVPayloadMap[hash].fBLOB;

  std::vector<char> buffer(spl.begin(), spl.end());
  std::vector<char>::iterator ibuffer = buffer.begin();

  unsigned int header = blob2UnsignedInt(getData(ibuffer));
  if (fVerbose) cout << " header: " << hex << header << dec << endl;

  int npix(0), ncol(0);
  while (ibuffer != buffer.end()) {
    constants a{};
    a.id = blob2UnsignedInt(getData(ibuffer));
    // ui_id, ui_ckdivend, ui_ckdivend2, ui_linkA, ui_linkB, ui_linkC, ui_linkM, columns, pixels.
    // linkM is the overflow encoding, not a fourth link quality.
    a.ckdivend = blob2UnsignedInt(getData(ibuffer));
    a.ckdivend2 = blob2UnsignedInt(getData(ibuffer));
    unsigned int linkA = blob2UnsignedInt(getData(ibuffer));
    unsigned int linkB = blob2UnsignedInt(getData(ibuffer));
    unsigned int linkC = blob2UnsignedInt(getData(ibuffer));
    unsigned int linkM = blob2UnsignedInt(getData(ibuffer));
    a.linkQual.push_back(static_cast<int>(linkA));
    a.linkQual.push_back(static_cast<int>(linkB));
    a.linkQual.push_back(static_cast<int>(linkC));
    if (linkM == 0) a.overflowRatio = 0.;
    else if (linkM == 1) a.overflowRatio = 9.99e99;
    else a.overflowRatio = 1. / static_cast<double>(linkM);

    ncol = blob2Int(getData(ibuffer));
    if (ncol > 0) {
      for (int i = 0; i < ncol; ++i) {
        int icol           = blob2Int(getData(ibuffer));
        unsigned int iqual = blob2UnsignedInt(getData(ibuffer));
        a.mcol.insert({ icol, static_cast<char>(iqual) });
      }
    }

    npix = blob2Int(getData(ibuffer));
    if (npix > 0) {
      for (int i = 0; i < npix; ++i) {
        int icol           = blob2Int(getData(ibuffer));
        int irow           = blob2Int(getData(ibuffer));
        unsigned int iqual = blob2UnsignedInt(getData(ibuffer));
        a.mpixel.insert({ icol*250 + irow, static_cast<char>(iqual) });
      }
    }

    fMapConstants.insert(make_pair(a.id, a));
  }
  if (fVerbose) cout << " inserted " << fMapConstants.size() << " constants" << endl;

  fMapConstantsIt = fMapConstants.begin();

  fCalPixelMask = dynamic_cast<calPixelMask*>(Mu3eConditions::instance()->getCalibration("pixelmask"));
  if (fCalPixelMask) {
    if (fVerbose) cout << "calPixelQualityLMV2::calculate1> found pixel mask with hash ->" << fCalPixelMask->getHash() << "<-" << endl;
  } else {
    if (fVerbose) cout << "calPixelQualityLMV2::calculate1> did not find pixel mask information" << endl;
    fCalPixelMask = 0;
  }
}


// ----------------------------------------------------------------------
calPixelQualityLMV2::Status calPixelQualityLMV2::getColStatus(unsigned int chipid, int icol) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return Status::ChipNotFound; // -- chip not found
  }
  return static_cast<Status>(fMapConstants[chipid].mcol[icol]);
}


// ----------------------------------------------------------------------
int calPixelQualityLMV2::getNpixWithStatus(unsigned int chipid, Status status, bool isolatedOnly) {
  if (fVerbose > 0) cout << "calPixelQualityLM::getNpixWithStatus> chipid = " << chipid << " status = " << status << endl;
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return -1; // -- chip not found
  }
  // -- n counts the defective pixels. If status == 0 (Good) was requested, then it is inverted at the end.
  int n(0);
  // -- check pixel status
  for (auto it: fMapConstants[chipid].mpixel) {
    if (fVerbose > 4) cout << "calPixelQualityLM::getNpixWithStatus> pixel = " << it.first << " status = " << static_cast<int>(it.second) << endl;
    if (Status::Good == status) {
      // -- count all pixels with bad status
      if (it.second != 0) n++;
    } else {
      if (it.second == status) n++;
    }
  }

  // -- check column status
  if (!isolatedOnly) {
    for (auto it: fMapConstants[chipid].mcol) {
      if (fVerbose > 4) cout << "calPixelQualityLM::getNpixWithStatus> column = " << it.first << " status = " << static_cast<int>(it.second)  << endl;
      if (Status::Good == status){
        // -- count all columns with bad status
        if (it.second != 0) n += 250;
      } else {
        if (it.second == status) n += 250; // -- all pixels in this column are defective
      }
    }


    // -- check link status. A size-1 vector is the M link and covers the chip.
    const vector<int>& linkQual = fMapConstants[chipid].linkQual;
    const int linkCols[] = {89, 84, 83};
    if (linkQual.size() == 3) {
      for (int i = 0; i < 3; ++i) {
        bool hit = (Status::Good == status) ? linkQual[i] != 0
                                            : linkQual[i] == static_cast<int>(status);
        if (hit) n += 250 * linkCols[i];
      }
    } else if (linkQual.size() == 1) {
      bool hit = (Status::Good == status) ? linkQual[0] != 0
                                          : linkQual[0] == static_cast<int>(status);
      if (hit) n += 250 * 256;
    }
  }

  // -- check masked pixels
  if (fCalPixelMask) {
    for (int icol = 0; icol < 256; icol++) {
      for (int irow = 0; irow < 250; irow++) {
        if (fCalPixelMask->getMasked(chipid, icol, irow) == Masked::Masked) {
          n++;
        }
      }
    }
    if (fVerbose > 0) cout << "calPixelQualityLM::getNpixWithStatus> chipID = " << chipid << " has " << n << " pixels masked" << endl;
  }

  if (Status::Good == status) {
    n = 256*250 - n;
    if (fVerbose > 0) cout << "calPixelQualityLM::getNpixWithStatus> chipID = " << chipid << " has " << n << " pixels with good status" << endl;
    //cout << "chipID = " << chipid << " has " << n << " pixels with good status" << endl;
  } else {
    //cout << "chipID = " << chipid << " has " << n << " pixels with status " << status << endl;
  }

  return n;
}


// ----------------------------------------------------------------------
int calPixelQualityLMV2::getNcolWithStatus(unsigned int chipid, Status status) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return -1; // -- chip not found
  }
  int n(0);
  for (int icol = 0; icol < 256; icol++) {
    if (getColStatus(chipid, icol) == status) n++;
  }
  return n;
}

// ----------------------------------------------------------------------
calPixelQualityLMV2::Status calPixelQualityLMV2::getStatus(unsigned int chipid, int icol, int irow) {
  // -- first check link status (any non-zero status, including dead links 7,8,9)
  const vector<int>& linkQual = fMapConstants[chipid].linkQual;
  if (linkQual.size() == 3) {
    if (linkQual[0] > 0 && icol >= 0 && icol <= 87) return static_cast<Status>(linkQual[0]);
    if (linkQual[1] > 0 && icol >= 88 && icol <= 171) return static_cast<Status>(linkQual[1]);
    if (linkQual[2] > 0 && icol >= 172 && icol <= 255) return static_cast<Status>(linkQual[2]);
  } else if (linkQual.size() == 1 && linkQual[0] > 0) {
    return static_cast<Status>(linkQual[0]);
  }
  // -- now check  column status
  if (fMapConstants[chipid].mcol.find(icol) != fMapConstants[chipid].mcol.end()) {
    return static_cast<Status>(fMapConstants[chipid].mcol[icol]);
  } 
  // -- check if the pixel is masked
  if (fCalPixelMask) {
    if (fCalPixelMask->getMasked(chipid, icol, irow) == Masked::Masked) {
      return Status::Masked;
    }
  }

  // -- finally check pixel status
  if (fMapConstants[chipid].mpixel.find(icol*250+irow) == fMapConstants[chipid].mpixel.end()) {
    return Status::Good;
  } else {
    return static_cast<Status>(fMapConstants[chipid].mpixel[icol*250+irow]);
  }
}


// ----------------------------------------------------------------------
int calPixelQualityLMV2::getCkdivend(unsigned int chipid) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return -1; // -- chip not found
  }
  return fMapConstants[chipid].ckdivend;
}


// ----------------------------------------------------------------------
int calPixelQualityLMV2::getCkdivend2(unsigned int chipid) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return -1; // -- chip not found
  }
  return fMapConstants[chipid].ckdivend2;
}


// ----------------------------------------------------------------------
int calPixelQualityLMV2::getToTGrade(unsigned int chipid) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return -1;
  }
  return fMapConstants[chipid].toTGrade;
}


// ----------------------------------------------------------------------
int calPixelQualityLMV2::getToAGrade(unsigned int chipid) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return -1;
  }
  return fMapConstants[chipid].toAGrade;
}


// ----------------------------------------------------------------------
void calPixelQualityLMV2::setToTGrade(unsigned int chipid, int grade) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) return;
  fMapConstants[chipid].toTGrade = grade;
}


// ----------------------------------------------------------------------
void calPixelQualityLMV2::setToAGrade(unsigned int chipid, int grade) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) return;
  fMapConstants[chipid].toAGrade = grade;
}


// ----------------------------------------------------------------------
void calPixelQualityLMV2::applyDetectorStatusJSON(string filename) {
  ifstream INS(filename);
  if (!INS.is_open()) {
    cout << "calPixelQualityLMV2::applyDetectorStatusJSON> Error, file " + filename + " not found" << endl;
    return;
  }
  json j;
  INS >> j;
  INS.close();

  if (!(j.contains("Detector") && j["Detector"].contains("Pixel") && j["Detector"]["Pixel"].is_array())) {
    cout << "calPixelQualityLMV2::applyDetectorStatusJSON> Error, no Detector.Pixel array in " << filename << endl;
    return;
  }

  int nUpdated(0), nMissing(0);
  for (const auto& chip : j["Detector"]["Pixel"]) {
    uint32_t id = chip.at("id").get<uint32_t>();
    auto it = fMapConstants.find(id);
    if (it == fMapConstants.end()) {
      ++nMissing;
      continue;
    }
    if (chip.contains("toTGrade")) it->second.toTGrade = chip.at("toTGrade").get<int>();
    if (chip.contains("totGrade")) it->second.toTGrade = chip.at("totGrade").get<int>();
    if (chip.contains("toAGrade")) it->second.toAGrade = chip.at("toAGrade").get<int>();
    ++nUpdated;
  }
  cout << "calPixelQualityLMV2::applyDetectorStatusJSON> updated " << nUpdated
       << " chips from " << filename;
  if (nMissing > 0) cout << ", " << nMissing << " JSON chips were not in the CSV map";
  cout << endl;
}


// ----------------------------------------------------------------------
bool calPixelQualityLMV2::isLinkDead(unsigned int chipid, unsigned int ilink) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return true; // -- chip not found
  }
  int qual = linkQualAt(chipid, ilink);
  if ((qual == Status::DeadChip) || (qual == Status::NoHits)
      || (qual == Status::Masked) || (qual == Status::NoMetadata)) {
    return true;
  }
  return false;
}


// ----------------------------------------------------------------------
bool calPixelQualityLMV2::isLinkBad(unsigned int chipid, unsigned int ilink) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return true; // -- chip not found
  }
  int qual = linkQualAt(chipid, ilink);
  if (qual != Status::Good) {
    return true;
  }
  return false;
}


// ----------------------------------------------------------------------
bool calPixelQualityLMV2::isLinkGood(unsigned int chipid, unsigned int ilink) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return false; // -- chip not found
  }
  int qual = linkQualAt(chipid, ilink);
  if (qual == Status::Good) {
    return true;
  }
  return false;
}


// ----------------------------------------------------------------------
bool calPixelQualityLMV2::isLinkNotBad(unsigned int chipid, unsigned int ilink) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return false; // -- chip not found
  }
  int qual = linkQualAt(chipid, ilink);
  if (qual == Status::Good 
    || qual == Status::Suspect 
    || qual == Status::DeclaredBad 
    || qual == Status::LVDSErrorLink 
    || qual == Status::LVDSErrorOtherLink 
    || qual == Status::LVDSErrorTopBottomEdge) {
    return true;
  }
  return false;
}


// ----------------------------------------------------------------------
bool calPixelQualityLMV2::isChipDead(unsigned int chipid) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return true; // -- chip not found
  }
  const vector<int>& linkQual = fMapConstants[chipid].linkQual;
  unsigned int cnt(0);
  for (unsigned int ilink = 0; ilink < linkQual.size(); ++ilink) {
    if (isLinkDead(chipid, ilink)) {
      cnt++;
    }
  }
  return (cnt == linkQual.size());
}


// ----------------------------------------------------------------------
bool calPixelQualityLMV2::isChipBad(unsigned int chipid) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return true; // -- chip not found
  }
  const vector<int>& linkQual = fMapConstants[chipid].linkQual;
  unsigned int cnt(0);
  for (unsigned int ilink = 0; ilink < linkQual.size(); ++ilink) {
    if (isLinkBad(chipid, ilink)) {
      cnt++;
    }
  }
  return (cnt == linkQual.size());
}


// ----------------------------------------------------------------------
bool calPixelQualityLMV2::isChipGood(unsigned int chipid) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return true; // -- chip not found
  }
  const vector<int>& linkQual = fMapConstants[chipid].linkQual;
  unsigned int cnt(0);
  for (unsigned int ilink = 0; ilink < linkQual.size(); ++ilink) {
    if (isLinkGood(chipid, ilink)) {
      cnt++;
    }
  }
  return (cnt == linkQual.size());
}


// ----------------------------------------------------------------------
bool calPixelQualityLMV2::isChipNotBad(unsigned int chipid) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return true; // -- chip not found
  }
  const vector<int>& linkQual = fMapConstants[chipid].linkQual;
  unsigned int cnt(0);
  for (unsigned int ilink = 0; ilink < linkQual.size(); ++ilink) {
    if (isLinkNotBad(chipid, ilink)) {
      cnt++;
    }
  }
  return (cnt == linkQual.size());
}

// ----------------------------------------------------------------------
double calPixelQualityLMV2::getLVDSOverflowRate(unsigned int chipid) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return -1.; // -- chip not found
  }
  return fMapConstants[chipid].overflowRatio;
}


// ----------------------------------------------------------------------
double calPixelQualityLMV2::getLVDSErrorRate(unsigned int chipid, unsigned int ilink) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return -1.; // -- chip not found
  }
  const vector<double>& r = fMapConstants[chipid].lvdsErrorRate;
  if (r.size() == 1) return r[0];
  if (ilink < r.size()) return r[ilink];
  return -1.;
}


// ----------------------------------------------------------------------
double calPixelQualityLMV2::getMedianHits(unsigned int chipid, unsigned int ilink) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return -1.;
  }
  const vector<double>& m = fMapConstants[chipid].medianHits;
  if (m.size() == 1) return m[0];
  if (ilink < m.size()) return m[ilink];
  return -1.;
}


// ----------------------------------------------------------------------
int calPixelQualityLMV2::getNPixNoHits(unsigned int chipid, unsigned int ilink) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return -1;
  }
  const vector<int>& n = fMapConstants[chipid].nPixNoHits;
  if (n.size() == 1) return n[0];
  if (ilink < n.size()) return n[ilink];
  return -1;
}


// ----------------------------------------------------------------------
void calPixelQualityLMV2::printPixelQuality(unsigned int chipid, Status desiredStatus) {
  int cols = getNcolWithStatus(chipid, desiredStatus);
  int pixels = getNpixWithStatus(chipid, desiredStatus);
  cout << "chipID: " << chipid << " Status (" << desiredStatus << ") ncol: " << cols << " npix: " << pixels << endl;
}


// ----------------------------------------------------------------------
void calPixelQualityLMV2::printBLOB(std::string sblob, int verbosity) {
  cout << printBLOBString(sblob, verbosity) << endl;
}


// ----------------------------------------------------------------------
string calPixelQualityLMV2::printBLOBString(std::string sblob, int verbosity) {
  // The blob carries no layout flag. A stored payload with the same bytes
  // supplies the schema and hash. makeBLOB() writes the V2 layout, so it
  // does not match an old payload and stays on the printer below.
  for (const auto& it : fTagIOVPayloadMap) {
    if (it.second.fBLOB != sblob) continue;
    if (1 == pixelQualityPayloadVersion(it.second.fSchema, it.first)) {
      calPixelQualityLM legacy;
      return legacy.printBLOBString(sblob, verbosity);
    }
    break;
  }

  stringstream ss;

  // Fresh makeBLOB() output has the current schema. A stored payload keeps the schema it was written with.
  bool hasGrades = true;
  bool hasMedianHits = true;
  for (const auto& it : fTagIOVPayloadMap) {
    if (it.second.fBLOB != sblob) continue;
    hasGrades = schemaHasTotToAGrades(it.second.fSchema);
    hasMedianHits = (string::npos != it.second.fSchema.find("medianHits"));
    break;
  }

  std::vector<char> buffer(sblob.begin(), sblob.end());
  std::vector<char>::iterator ibuffer = buffer.begin();

  unsigned int header = blob2UnsignedInt(getData(ibuffer));
  ss << "calPixelQualityLMV2::printBLOB(string)" << endl;
  ss << "   header: " << hex << header << dec << endl;

  while (ibuffer != buffer.end()) {
    // -- chipID
    unsigned int chipID = blob2UnsignedInt(getData(ibuffer));
    // -- i_link[ui_qual]
    int nLinkQual = blob2Int(getData(ibuffer));
    ss << "   chipID: " << chipID << " link status";
    ss << (nLinkQual == 1 ? " M:" : " A/B/C:");
    for (int i = 0; i < nLinkQual; ++i) {
      unsigned int qual = blob2UnsignedInt(getData(ibuffer));
      ss << (i ? "/" : " ") << qual;
    }
    ss << endl;
    // -- get number of column entries
    int ncol = blob2Int(getData(ibuffer));
    if (ncol > 0) { 
      ss << "     column status " << ncol << " (col/qual): ";
      for (int i = 0; i < ncol; ++i) {
        int icol           = blob2Int(getData(ibuffer));
        unsigned int iqual = blob2UnsignedInt(getData(ibuffer));
        ss << icol << "/" << iqual << (i < ncol-1? ", ":"");
      }
      ss << endl;
    }
    // -- get number of pixel entries
    int npix = blob2Int(getData(ibuffer));
    if (npix > 0) { 
      ss << "     defective pixels " << npix << " (col/row/qual): " ;
      if (verbosity > 0) {
        for (int i = 0; i < npix; ++i) {
          int icol           = blob2Int(getData(ibuffer));
          int irow           = blob2Int(getData(ibuffer));
          unsigned int iqual = blob2UnsignedInt(getData(ibuffer));
          ss << icol << "/" << irow << "/" << iqual << (i < npix-1? ", ":"");
        }
      } else {
        ss << "(suppressed) ";
      }
    }
    // -- get link error rate and overflow
    int nlnk = blob2Int(getData(ibuffer));
    ss << "     LVDS error rate: ";
    if (nlnk == 1) ss << " M:";
    else if (nlnk == 3) ss << " A/B/C:";
    else ss << ":";
    for (int i = 0; i < nlnk; ++i) {
      double lvdserrrate = blob2Double(getData(ibuffer));
      ss << (i ? "/" : " ") << lvdserrrate;
    }
    double overflowRatio = blob2Double(getData(ibuffer));
    ss << "  overflow ratio: " << overflowRatio;
    // Same order as calculate(): link strings, then the DAC block.
    string linkMask = getStringData(ibuffer);
    string linkMatrix = getStringData(ibuffer);
    ss << " link mask: " << linkMask << ", link matrix: " << linkMatrix << endl;
    ss << "     DACs: ";
    for (const string& name : vector<string>{
        "VNTimerDel", "VPTimerDel", "VNDAC", "VPFoll", "VNComp", "VNHB", "VPComp2", "VPPump", "VNLVDSDel", "VNLVDS",
        "VNDcl", "VPDcl", "VNDelPreEmp", "VPDelPreEmp", "VNDelDcl", "VPDelDcl", "VNDelDclMux", "VPDelDclMux",
        "VNVCO", "VPVCO", "VNOutPix", "VPLoadPix", "VNBiasPix", "BLResDig", "VNPix2", "VPDAC", "VPComp1", "VNDel",
        "VNRegC", "VNFollPix", "VNFBPix", "VNPix", "ThRes", "BLResPix", "BiasBlock_on", "Bandgap_on",
        "SelFast", "timerend", "ckdivend", "ckdivend2",
        "vcal", "BLPix", "ThPix", "ThHigh", "ThLow", "ThHigh2", "ThLow2", "Baseline", "VDAC1", "ref_Vss"
      }) {
      unsigned int value = blob2UnsignedInt(getData(ibuffer));
      for (const string& s : vector<string>{"ckdivend", "ckdivend2", "VNDcl", "VNLVDS", 
        "VNLVDSDel", "VNOutPix", "VPDAC", "VPDcl", "VPTimerDel", 
        "ThLow", "ThHigh", "BLPix"}) {
        if (name == s) ss << name << ": " << value << ", ";
      }
    }
    ss << endl;
    unsigned int toTGrade = blob2UnsignedInt(getData(ibuffer));
    unsigned int toAGrade = blob2UnsignedInt(getData(ibuffer));
    ss << "     toTGrade: " << toTGrade << ", toAGrade: " << toAGrade << endl;
    int nMed = blob2Int(getData(ibuffer));
    ss << "     median hits:";
    if (nMed == 1) ss << " M:";
    else if (nMed == 3) ss << " A/B/C:";
    else ss << ":";
    for (int i = 0; i < nMed; ++i) {
      ss << (i ? "/" : " ") << blob2Double(getData(ibuffer));
    }
    ss << endl;
    int nNoHits = blob2Int(getData(ibuffer));
    ss << "     nPixNoHits:";
    if (nNoHits == 1) ss << " M:";
    else if (nNoHits == 3) ss << " A/B/C:";
    else ss << ":";
    for (int i = 0; i < nNoHits; ++i) {
      ss << (i ? "/" : " ") << blob2Int(getData(ibuffer));
    }
    ss << endl;
  }
  return ss.str();
}


// ----------------------------------------------------------------------
string calPixelQualityLMV2::makeBLOB() {
  stringstream s;
  unsigned int header(0xdeadface);
  s << dumpArray(uint2Blob(header));

  // chipID, links, columns, pixels, link rates, overflow, link strings, DACs
  for (auto it: fMapConstants) {
    s << dumpArray(uint2Blob(it.first));
    constants a = it.second;

    s << dumpArray(int2Blob(static_cast<int>(a.linkQual.size())));
    for (int qual : a.linkQual) s << dumpArray(uint2Blob(static_cast<unsigned int>(qual)));

    // -- get number of column entries
    int ncol = a.mcol.size();
    s << dumpArray(int2Blob(ncol));
    for (auto it: a.mcol) {
      int icol = it.first;
      unsigned int iqual = static_cast<unsigned int>(it.second);
      s << dumpArray(int2Blob(icol));
      s << dumpArray(uint2Blob(iqual));
    }

    // -- get number of pixel entries
    int npix = a.mpixel.size();
    s << dumpArray(int2Blob(npix));
    for (auto it: a.mpixel) {
      int idx = it.first;
      int icol = idx/250;
      int irow = idx%250;
      unsigned int iqual = static_cast<unsigned int>(it.second);
      s << dumpArray(int2Blob(icol));
      s << dumpArray(int2Blob(irow));
      s << dumpArray(uint2Blob(iqual));
    }

    s << dumpArray(int2Blob(static_cast<int>(a.lvdsErrorRate.size())));
    for (double rate : a.lvdsErrorRate) s << dumpArray(double2Blob(rate));
    s << dumpArray(double2Blob(a.overflowRatio));
    s << dumpVector(string2Blob(a.linkMask));
    s << dumpVector(string2Blob(a.linkMatrix));

    auto u = [&](unsigned int v) { s << dumpArray(uint2Blob(v)); };
    u(a.VNTimerDel); u(a.VPTimerDel); u(a.VNDAC); u(a.VPFoll); u(a.VNComp); u(a.VNHB);
    u(a.VPComp2); u(a.VPPump); u(a.VNLVDSDel); u(a.VNLVDS);
    u(a.VNDcl); u(a.VPDcl); u(a.VNDelPreEmp); u(a.VPDelPreEmp); u(a.VNDelDcl); u(a.VPDelDcl);
    u(a.VNDelDclMux); u(a.VPDelDclMux);
    u(a.VNVCO); u(a.VPVCO); u(a.VNOutPix); u(a.VPLoadPix); u(a.VNBiasPix); u(a.BLResDig);
    u(a.VNPix2); u(a.VPDAC); u(a.VPComp1); u(a.VNDel);
    u(a.VNRegC); u(a.VNFollPix); u(a.VNFBPix); u(a.VNPix); u(a.ThRes); u(a.BLResPix);
    u(a.BiasBlock_on); u(a.Bandgap_on);
    u(a.SelFast); u(a.timerend); u(a.ckdivend); u(a.ckdivend2);
    u(a.vcal); u(a.BLPix); u(a.ThPix); u(a.ThHigh); u(a.ThLow); u(a.ThHigh2); u(a.ThLow2);
    u(a.Baseline); u(a.VDAC1); u(a.ref_Vss);
    u(static_cast<unsigned int>(a.toTGrade));
    u(static_cast<unsigned int>(a.toAGrade));
    // All V2 payloads carry one medianHits and nPixNoHits entry per link.
    vector<double> medianHits = a.medianHits;
    vector<int> nPixNoHits = a.nPixNoHits;
    if (medianHits.size() != a.linkQual.size()) medianHits.assign(a.linkQual.size(), 0.);
    if (nPixNoHits.size() != a.linkQual.size()) nPixNoHits.assign(a.linkQual.size(), 0);
    s << dumpArray(int2Blob(static_cast<int>(medianHits.size())));
    for (double hits : medianHits) s << dumpArray(double2Blob(hits));
    s << dumpArray(int2Blob(static_cast<int>(nPixNoHits.size())));
    for (int n : nPixNoHits) s << dumpArray(int2Blob(n));
  }
  return s.str();
}


// ----------------------------------------------------------------------
void calPixelQualityLMV2::readCsv(string filename) {
  // cout << "calPixelQualityLM::readCsv> reset fMapConstants" << endl;
  fMapConstants.clear();

  string spl("");
  ifstream INS(filename);
  if (!INS.is_open()) {
    cout << ("calPixelQualityLM::readCsv> Error, file "
             + filename + " not found")
         << endl;
  }

  vector<string> vline;
  while (getline(INS, spl)) {
    if (string::npos == spl.find("#")) {
      vline.push_back(spl);
    }
  }
  INS.close();

  for (unsigned int it = 0; it < vline.size(); ++it) {
    constants a;
    vector<string> tokens = split(vline[it], ',');
    // -- chipID, then i_link[ui_qual]
    a.id = stoi(tokens[0]);
    int nLinkQual = stoi(tokens[1]);
    a.linkQual.clear();
    for (int i = 0; i < nLinkQual; ++i) a.linkQual.push_back(stoi(tokens[2 + i]));
    // -- initialize column map
    int base = 2 + nLinkQual;
    int ncol = stoi(tokens[base]);
    a.mcol.clear();
    for (int ipix = 0; ipix < ncol; ++ipix) {
      int icol           = stoi(tokens[base + 1 + 2*ipix]);
      unsigned int iqual = stoi(tokens[base + 1 + 2*ipix + 1]);
      a.mcol[icol] = static_cast<char>(iqual);
    }
    // -- initialize pixel map
    int npix = stoi(tokens[base + 1 + 2*ncol]);
    a.mpixel.clear();
    for (int ipix = 0; ipix < npix; ++ipix) {
      int icol           = stoi(tokens[base + 2 + 2*ncol + ipix*3]);
      int irow           = stoi(tokens[base + 2 + 2*ncol + ipix*3 + 1]);
      int iqual          = stoi(tokens[base + 2 + 2*ncol + ipix*3 + 2]);
      a.mpixel[icol*250 + irow] = static_cast<char>(iqual);
    }
    // nlnk[,lvdserrrate], overflow, link strings, then the DAC block.
    // ckdivend and ckdivend2 sit after timerend, as in the schema.
    int k = base + 2 + 2*ncol + npix*3;
    int nRate = stoi(tokens[k++]);
    a.lvdsErrorRate.clear();
    for (int i = 0; i < nRate; ++i) a.lvdsErrorRate.push_back(stod(tokens[k++]));
    a.overflowRatio = stod(tokens[k++]);
    a.linkMask = tokens[k++];
    a.linkMatrix = tokens[k++];
    auto dac = [&](uint32_t& v) { v = static_cast<uint32_t>(stoul(tokens[k++])); };
    dac(a.VNTimerDel); dac(a.VPTimerDel); dac(a.VNDAC); dac(a.VPFoll); dac(a.VNComp); dac(a.VNHB);
    dac(a.VPComp2); dac(a.VPPump); dac(a.VNLVDSDel); dac(a.VNLVDS);
    dac(a.VNDcl); dac(a.VPDcl); dac(a.VNDelPreEmp); dac(a.VPDelPreEmp); dac(a.VNDelDcl); dac(a.VPDelDcl);
    dac(a.VNDelDclMux); dac(a.VPDelDclMux);
    dac(a.VNVCO); dac(a.VPVCO); dac(a.VNOutPix); dac(a.VPLoadPix); dac(a.VNBiasPix); dac(a.BLResDig);
    dac(a.VNPix2); dac(a.VPDAC); dac(a.VPComp1); dac(a.VNDel);
    dac(a.VNRegC); dac(a.VNFollPix); dac(a.VNFBPix); dac(a.VNPix); dac(a.ThRes); dac(a.BLResPix);
    dac(a.BiasBlock_on); dac(a.Bandgap_on);
    dac(a.SelFast); dac(a.timerend); dac(a.ckdivend); dac(a.ckdivend2);
    dac(a.vcal); dac(a.BLPix); dac(a.ThPix); dac(a.ThHigh); dac(a.ThLow); dac(a.ThHigh2); dac(a.ThLow2);
    dac(a.Baseline); dac(a.VDAC1); dac(a.ref_Vss);

    int nMed = stoi(tokens[k++]);
    a.medianHits.clear();
    for (int i = 0; i < nMed; ++i) a.medianHits.push_back(stod(tokens[k++]));
    int nNoHits = stoi(tokens[k++]);
    a.nPixNoHits.clear();
    for (int i = 0; i < nNoHits; ++i) a.nPixNoHits.push_back(stoi(tokens[k++]));
    fMapConstants.insert(make_pair(a.id, a));
  }

  // -- set iterator over all constants to the start of the map
  fMapConstantsIt = fMapConstants.begin();
}


// ----------------------------------------------------------------------
void calPixelQualityLMV2::writeCsv(string filename) {
  ofstream OUTS(filename);
  OUTS << setprecision(17);
  OUTS << "#chipID,nlink[,qual],ncol[,icol,iqual],npix[,icol,irow,iqual]"
       << ",nlink[,lvdserrrate],ovflratio,linkMask,linkMatrix"
       << ",VNTimerDel,VPTimerDel,VNDAC,VPFoll,VNComp,VNHB,VPComp2,VPPump,VNLVDSDel,VNLVDS"
       << ",VNDcl,VPDcl,VNDelPreEmp,VPDelPreEmp,VNDelDcl,VPDelDcl,VNDelDclMux,VPDelDclMux"
       << ",VNVCO,VPVCO,VNOutPix,VPLoadPix,VNBiasPix,BLResDig,VNPix2,VPDAC,VPComp1,VNDel"
       << ",VNRegC,VNFollPix,VNFBPix,VNPix,ThRes,BLResPix,BiasBlock_on,Bandgap_on"
       << ",SelFast,timerend,ckdivend,ckdivend2"
       << ",vcal,BLPix,ThPix,ThHigh,ThLow,ThHigh2,ThLow2,Baseline,VDAC1,ref_Vss"
       << ",nlink[,medianHits],nlink[,nPixNoHits]"
       << " NB: nlink 3 = A,B,C; nlink 1 = M. 0 = good, 1 = noisy, 2 = suspect, 3 = declared bad, 9 = turned off"
       << endl;

  for (auto it: fMapConstants) {
    const constants& a = it.second;
    OUTS << it.first << "," << a.linkQual.size();
    for (int qual : a.linkQual) OUTS << "," << qual;
    OUTS << "," << a.mcol.size();
    for (auto itC: a.mcol) {
      OUTS << "," << itC.first;
      OUTS << "," << static_cast<int>(itC.second);
    }
    OUTS << "," << a.mpixel.size();
    for (auto itP: a.mpixel) {
      OUTS << "," << itP.first/250 << "," << itP.first%250 << "," << static_cast<int>(itP.second);
    }
    OUTS << "," << a.lvdsErrorRate.size();
    for (double rate : a.lvdsErrorRate) OUTS << "," << rate;
    OUTS << "," << a.overflowRatio << "," << a.linkMask << "," << a.linkMatrix;
    auto dac = [&](uint32_t v) { OUTS << "," << v; };
    dac(a.VNTimerDel); dac(a.VPTimerDel); dac(a.VNDAC); dac(a.VPFoll); dac(a.VNComp); dac(a.VNHB);
    dac(a.VPComp2); dac(a.VPPump); dac(a.VNLVDSDel); dac(a.VNLVDS);
    dac(a.VNDcl); dac(a.VPDcl); dac(a.VNDelPreEmp); dac(a.VPDelPreEmp); dac(a.VNDelDcl); dac(a.VPDelDcl);
    dac(a.VNDelDclMux); dac(a.VPDelDclMux);
    dac(a.VNVCO); dac(a.VPVCO); dac(a.VNOutPix); dac(a.VPLoadPix); dac(a.VNBiasPix); dac(a.BLResDig);
    dac(a.VNPix2); dac(a.VPDAC); dac(a.VPComp1); dac(a.VNDel);
    dac(a.VNRegC); dac(a.VNFollPix); dac(a.VNFBPix); dac(a.VNPix); dac(a.ThRes); dac(a.BLResPix);
    dac(a.BiasBlock_on); dac(a.Bandgap_on);
    dac(a.SelFast); dac(a.timerend); dac(a.ckdivend); dac(a.ckdivend2);
    dac(a.vcal); dac(a.BLPix); dac(a.ThPix); dac(a.ThHigh); dac(a.ThLow); dac(a.ThHigh2); dac(a.ThLow2);
    dac(a.Baseline); dac(a.VDAC1); dac(a.ref_Vss);
    vector<double> medianHits = a.medianHits;
    vector<int> nPixNoHits = a.nPixNoHits;
    if (medianHits.size() != a.linkQual.size()) medianHits.assign(a.linkQual.size(), 0.);
    if (nPixNoHits.size() != a.linkQual.size()) nPixNoHits.assign(a.linkQual.size(), 0);
    OUTS << "," << medianHits.size();
    for (double hits : medianHits) OUTS << "," << hits;
    OUTS << "," << nPixNoHits.size();
    for (int n : nPixNoHits) OUTS << "," << n;
    OUTS << endl;
  }
  OUTS.close();
}


// ----------------------------------------------------------------------
calPixelQualityLMV2::Status calPixelQualityLMV2::getLinkStatus(unsigned int chipid, int ilink) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return Status::ChipNotFound; // -- chip not found
  }
  
  int qual = linkQualAt(chipid, ilink);
  if (qual < 0) return Status::ChipNotFound;
  return static_cast<Status>(qual);
}
