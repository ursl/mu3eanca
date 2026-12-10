#include "cdbUtil.hh"

#include <iostream>
#include <sstream>
#include "calPixelQualityLMV2.hh"
#include "calPixelMask.hh"
#include "Mu3eConditions.hh"



using namespace std;

// ----------------------------------------------------------------------
calPixelQualityLMV2::calPixelQualityLMV2(cdbAbs *db) : calAbs(db) {
  fCalPixelMask = 0; 
}


// ----------------------------------------------------------------------
int calPixelQualityLMV2::linkQualAt(unsigned int chipid, int ilink) const {
  const vector<int>& q = fMapConstants.at(chipid).linkQual;
  if (q.size() == 3 && ilink >= 0 && ilink <= 2) return q[ilink];
  if (q.size() == 1 && ilink == 3) return q[0];
  return -1;
}


// ----------------------------------------------------------------------
string calPixelQualityLMV2::statusToString(Status status) {
  // -- Update this when adding new Status values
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
    default: return "Unknown";
  }
}


// ----------------------------------------------------------------------
string calPixelQualityLMV2::getStatusDocumentation() {
  // -- List of all Status enum values - update this when adding new Status values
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
    Masked
  };
  
  stringstream ss;
  bool first = true;
  for (Status s : allStatuses) {
    if (!first) ss << ", ";
    ss << static_cast<int>(s) << "=" << statusToString(s);
    first = false;
  }
  ss << ". M-link=nhit/ovfl";
  return ss.str();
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
void calPixelQualityLMV2::calculate(string hash) {
  if (fVerbose) cout << "calPixelQualityLM::calculate() with "
                     << "fHash ->" << hash << "<-";
  fMapConstants.clear();
  string spl = fTagIOVPayloadMap[hash].fBLOB;

  std::vector<char> buffer(spl.begin(), spl.end());
  std::vector<char>::iterator ibuffer = buffer.begin();

  unsigned int header = blob2UnsignedInt(getData(ibuffer));
  if (fVerbose) cout << " header: " << hex << header << dec;

  int npix(0), ncol(0);
  while (ibuffer != buffer.end()) {
    constants a;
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
    // -- get number of link entries
    int nlink = blob2Int(getData(ibuffer));
    if (1 == nlink) {
      a.lvdserrrateM = blob2Double(getData(ibuffer));
      a.lvdserrrateA = 0.0;
      a.lvdserrrateB = 0.0;
      a.lvdserrrateC = 0.0;
    } 
    if (nlink > 1) {
      a.lvdserrrateA = blob2Double(getData(ibuffer));
      a.lvdserrrateB = blob2Double(getData(ibuffer));
      a.lvdserrrateC = blob2Double(getData(ibuffer));
      a.lvdserrrateM = blob2Double(getData(ibuffer));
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
calPixelQualityLMV2::Status calPixelQualityLMV2::getColStatus(unsigned int chipid, int icol) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return Status::ChipNotFound; // -- chip not found
  }
  return static_cast<Status>(fMapConstants[chipid].mcol[icol]);
}


// ----------------------------------------------------------------------
int calPixelQualityLMV2::getNpixWithStatus(unsigned int chipid, Status status) {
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
bool calPixelQualityLMV2::isLinkBad(unsigned int chipid, int ilink) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return true; // -- chip not found
  }
  int qual = linkQualAt(chipid, ilink);
  if (qual < 0) return true;
  return qual > 0;
}


// ----------------------------------------------------------------------
bool calPixelQualityLMV2::isLinkDead(unsigned int chipid, int ilink) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return true; // -- chip not found
  }
  int qual = linkQualAt(chipid, ilink);
  return qual < 0 || qual == 7 || qual == 8 || qual == 9;
}


// ----------------------------------------------------------------------
bool calPixelQualityLMV2::isChipDead(unsigned int chipid) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return true; // -- chip not found
  }
  if (fMapConstants[chipid].linkQual.size() == 1) return isLinkDead(chipid, 3);
  int cntDeadLinks(0); 
  for (int ilink = 0; ilink < 3; ++ilink) { 
    if (isLinkDead(chipid, ilink)) {
      cntDeadLinks++;
    }
  }
  return cntDeadLinks == 3;
}


// ----------------------------------------------------------------------
double calPixelQualityLMV2::getLVDSOverflowRate(unsigned int chipid) {
  if (fMapConstants.find(chipid) == fMapConstants.end()) {
    return -1.; // -- chip not found
  }
  return fMapConstants[chipid].overflowRatio;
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
  stringstream ss;

  std::vector<char> buffer(sblob.begin(), sblob.end());
  std::vector<char>::iterator ibuffer = buffer.begin();

  unsigned int header = blob2UnsignedInt(getData(ibuffer));
  ss << "calPixelQuality::printBLOB(string)" << endl;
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
      ss << "            column status " << ncol << " (col/qual): ";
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
      ss << "            defective pixels " << npix << " (col/row/qual): " ;
      if (verbosity > 0) {
        for (int i = 0; i < npix; ++i) {
          int icol           = blob2Int(getData(ibuffer));
          int irow           = blob2Int(getData(ibuffer));
          unsigned int iqual = blob2UnsignedInt(getData(ibuffer));
          ss << icol << "/" << irow << "/" << iqual << (i < npix-1? ", ":"");
        }
        ss << endl;
      } else {
        ss << "(suppressed) " << endl;
      }
    }
    // -- get link error rate and overflow 
    int nlnk = blob2Int(getData(ibuffer));
    if (1 == nlnk) {
      double lvdserrrate = blob2Double(getData(ibuffer));
      ss << "            linkM LVDS error rate: " << lvdserrrate << endl;
    } else {
      for (int i = 0; i < nlnk; ++i) {
        double lvdserrrate = blob2Double(getData(ibuffer));
        ss << "            link " << i << " LVDS error rate: " << lvdserrrate << endl;
      }
    }
    double overflowRatio = blob2Double(getData(ibuffer));
    ss << "            overflow ratio: " << overflowRatio << endl;
    // Same order as calculate(): link strings, then the DAC block.
    getStringData(ibuffer);
    getStringData(ibuffer);
    auto showDac = [&](const string& name, unsigned int value) {
      for (const char* s : {"VNDcl", "VNLVDS", "VNLVDSDel", "VNOutPix", "VPDAC", "VPDcl", "VPTimerDel", "ThLow"}) {
        if (name == s) {
          ss << "            " << name << ": " << value << endl;
          return;
        }
      }
    };
    for (const char* name : {
        "VNTimerDel", "VPTimerDel", "VNDAC", "VPFoll", "VNComp", "VNHB", "VPComp2", "VPPump", "VNLVDSDel", "VNLVDS",
        "VNDcl", "VPDcl", "VNDelPreEmp", "VPDelPreEmp", "VNDelDcl", "VPDelDcl", "VNDelDclMux", "VPDelDclMux",
        "VNVCO", "VPVCO", "VNOutPix", "VPLoadPix", "VNBiasPix", "BLResDig", "VNPix2", "VPDAC", "VPComp1", "VNDel",
        "VNRegC", "VNFollPix", "VNFBPix", "VNPix", "ThRes", "BLResPix", "BiasBlock_on", "Bandgap_on",
        "SelFast", "timerend", "ckdivend", "ckdivend2",
        "vcal", "BLPix", "ThPix", "ThHigh", "ThLow", "ThHigh2", "ThLow2", "Baseline", "VDAC1", "ref_Vss"
      }) {
      showDac(name, blob2UnsignedInt(getData(ibuffer)));
    }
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

    // nlink 1 is the M rate alone. nlink > 1 is read back as the four A/B/C/M rates.
    if (a.lvdserrrateA == 0. && a.lvdserrrateB == 0. && a.lvdserrrateC == 0.) {
      s << dumpArray(int2Blob(1));
      s << dumpArray(double2Blob(a.lvdserrrateM));
    } else {
      s << dumpArray(int2Blob(4));
      s << dumpArray(double2Blob(a.lvdserrrateA));
      s << dumpArray(double2Blob(a.lvdserrrateB));
      s << dumpArray(double2Blob(a.lvdserrrateC));
      s << dumpArray(double2Blob(a.lvdserrrateM));
    }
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
  }
  return s.str();
}


// ----------------------------------------------------------------------
string calPixelQualityLMV2::makeBLOB(const map<unsigned int, vector<double>>& m) {
  stringstream s;
  unsigned int header(0xdeadface);
  s << dumpArray(uint2Blob(header));

  // -- format of m
  // chipID => ckdivend,ckdivend2,linkA,linkB,linkC,linkM,ncol[,icol,iqual],npix[,icol,irow,iqual]
  for (auto it: m) {
    s << dumpArray(uint2Blob(it.first));
    // -- ckdivend and ckdivend2
    s << dumpArray(uint2Blob(31));
    s << dumpArray(uint2Blob(31));
    // -- link words (dummy for now)
    s << dumpArray(uint2Blob(0));
    s << dumpArray(uint2Blob(0));
    s << dumpArray(uint2Blob(0));
    s << dumpArray(uint2Blob(0));
    int npix = it.second.size()/3;
    s << dumpArray(int2Blob(npix));
    for (int ipix = 0; ipix < npix; ++ipix) {
      int idx   = ipix*3;
      int icol  = static_cast<int>(it.second[idx]);
      idx       = ipix*3 + 1;
      int irow  = static_cast<int>(it.second[idx]);
      idx       = ipix*3 + 2;
      int iqual = static_cast<int>(it.second[idx]);

      s << dumpArray(int2Blob(icol));
      s << dumpArray(int2Blob(irow));
      s << dumpArray(int2Blob(iqual));
    }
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
    // -- chipID
    a.id = stoi(tokens[0]);
    a.ckdivend = stoi(tokens[1]);
    a.ckdivend2 = stoi(tokens[2]);
    int nLinkQual = stoi(tokens[3]);
    a.linkQual.clear();
    for (int i = 0; i < nLinkQual; ++i) a.linkQual.push_back(stoi(tokens[4 + i]));
    // -- initialize column map
    int base = 4 + nLinkQual;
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
    fMapConstants.insert(make_pair(a.id, a));
  }

  // -- set iterator over all constants to the start of the map
  fMapConstantsIt = fMapConstants.begin();
}


// ----------------------------------------------------------------------
void calPixelQualityLMV2::writeCsv(string filename) {
  ofstream OUTS(filename);
  OUTS << "#chipID,ckdivend,ckdivend2,nlink[,qual],ncol[,icol,iqual],npix[,icol,irow,iqual] NB: nlink 3 = A,B,C; nlink 1 = M. 0 = good, 1 = noisy, 2 = suspect, 3 = declared bad, 9 = turned off" << endl;

 
  for (auto it: fMapConstants) {
    OUTS << it.first << "," << it.second.ckdivend << "," << it.second.ckdivend2 << ","
         << it.second.linkQual.size();
    for (int qual : it.second.linkQual) OUTS << "," << qual;
    OUTS << ",";
    OUTS << it.second.mcol.size();
    for (auto itC: it.second.mcol) {
      OUTS << "," << itC.first;
      OUTS << "," << static_cast<int>(itC.second);
    }
    OUTS << "," << it.second.mpixel.size();
    for (auto itP: it.second.mpixel) {
      OUTS << "," << itP.first/250 << "," << itP.first%250 << "," << static_cast<int>(itP.second);
    }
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

