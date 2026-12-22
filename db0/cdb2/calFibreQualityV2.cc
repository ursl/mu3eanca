#include "calFibreQualityV2.hh"
#include "calFibreQuality.hh"

#include "cdbUtil.hh"

#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cctype>
#include <algorithm>
#include <map>
#include <vector>

#include <nlohmann/json.hpp>

using namespace std;
using json = nlohmann::ordered_json;

// ----------------------------------------------------------------------
calFibreQualityV2::calFibreQualityV2(cdbAbs *db) : calAbs(db) {
}


// ----------------------------------------------------------------------
bool calFibreQualityV2::getNextID(uint32_t &ID) {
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
calFibreQualityV2::calFibreQualityV2(cdbAbs *db, string tag) : calAbs(db, tag) {
  if (fVerbose) cout << "calFibreQualityV2 created and registered with tag ->" << fTag << "<-"
                     << endl;
}


// ----------------------------------------------------------------------
calFibreQualityV2::~calFibreQualityV2() {
  fMapConstants.clear();
  if (fVerbose > 0) cout << "this is the end of calFibreQualityV2 with tag ->" << fTag << "<-" << endl;
}


// ----------------------------------------------------------------------
calFibreQualityV2::Status calFibreQualityV2::getAsicStatus(uint32_t asicID) {
  if (fMapConstants.find(asicID) == fMapConstants.end()) {
    return ChannelNotFound;
  }
  if (getAsicLock(asicID) && getAsicHasData(asicID)) {
    return Good;
  } else if (!getAsicLock(asicID)) {
    return Noisy;
  } else if (!getAsicHasData(asicID)) {
    return Dead;
  }
  return Unset;
}

// ----------------------------------------------------------------------
bool calFibreQualityV2::getAsicLock(uint32_t asicID) {
  if (fMapConstants.find(asicID) == fMapConstants.end()) {
    return false;
  }
  return fMapConstants[asicID].lock;
}

// ----------------------------------------------------------------------
bool calFibreQualityV2::getAsicHasData(uint32_t asicID) {
  if (fMapConstants.find(asicID) == fMapConstants.end()) {
    return false;
  }
  return fMapConstants[asicID].hasData;
}

// ----------------------------------------------------------------------
bool calFibreQualityV2::getAsicMasked(uint32_t asicID) {
  if (fMapConstants.find(asicID) == fMapConstants.end()) {
    return false;
  }
  return fMapConstants[asicID].masked;
}

// ----------------------------------------------------------------------
int calFibreQualityV2::getAsicQuality(uint32_t asicID) {
  if (fMapConstants.find(asicID) == fMapConstants.end()) {
    return -1;
  }
  return fMapConstants[asicID].quality;
}

// ----------------------------------------------------------------------
double calFibreQualityV2::getAsicThreshold(uint32_t asicID) {
  if (fMapConstants.find(asicID) == fMapConstants.end()) {
    return -1.0;
  }
  return fMapConstants[asicID].threshold;
}

// ----------------------------------------------------------------------
double calFibreQualityV2::getAsicEfficiency(uint32_t asicID) {
  if (fMapConstants.find(asicID) == fMapConstants.end()) {
    return -1.0;
  }
  return fMapConstants[asicID].efficiency;
}

// ----------------------------------------------------------------------
int calFibreQualityV2::getAsicNMaskedCh(uint32_t asicID) {
  if (fMapConstants.find(asicID) == fMapConstants.end()) {
    return -1;
  }
  return fMapConstants[asicID].n_masked_ch;
}

// ----------------------------------------------------------------------
double calFibreQualityV2::getAsicMeanOffset(uint32_t asicID) {
  if (fMapConstants.find(asicID) == fMapConstants.end()) {
    return -1.0;
  }
  return fMapConstants[asicID].mean_offset;
}

// ----------------------------------------------------------------------
double calFibreQualityV2::getAsicSetPe(uint32_t asicID) {
  if (fMapConstants.find(asicID) == fMapConstants.end()) {
    return -1.0;
  }
  return fMapConstants[asicID].set_pe;
}

// ----------------------------------------------------------------------
// "fibrequality_" does not occur inside "fibrequalityv2_" (the next character is "v").
int calFibreQualityV2::fibreQualityPayloadVersion(const string& schema, const string& hash) const {
  if (string::npos != hash.find("fibrequalityv2_")) return 2;
  if (string::npos != hash.find("fibrequality_")) return 1;
  if (string::npos != schema.find("i_n_masked_ch")) return 2;
  if (string::npos != schema.find("thr,eff")) return 1;
  return 2;
}


// ----------------------------------------------------------------------
void calFibreQualityV2::calculate(string hash) {
  const payload& pl = fTagIOVPayloadMap[hash];
  int version = fibreQualityPayloadVersion(pl.fSchema, hash);
  if (fVerbose > 0) cout << "calFibreQualityV2::calculate() with "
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
  if (fVerbose > 0) cout << " header: " << hex << header << dec;
  while (ibuffer != buffer.end()) {
    constants cq{};
    cq.id = blob2UnsignedInt(getData(ibuffer));
    cq.quality = blob2Int(getData(ibuffer));
    cq.lock = blob2Int(getData(ibuffer));
    cq.hasData = blob2Int(getData(ibuffer));
    cq.masked = blob2Int(getData(ibuffer));
    cq.threshold = blob2Double(getData(ibuffer));
    cq.efficiency = blob2Double(getData(ibuffer));
    cq.n_masked_ch = blob2Int(getData(ibuffer));
    cq.mean_offset = blob2Double(getData(ibuffer));
    cq.set_pe = blob2Double(getData(ibuffer));
    fMapConstants.insert(make_pair(cq.id, cq));
  }
  if (fVerbose > 0) cout << " inserted " << fMapConstants.size() << " constants" << endl;
  // -- set iterator over all constants to the start of the map
  fMapConstantsIt = fMapConstants.begin();
}


// ----------------------------------------------------------------------
void calFibreQualityV2::calculate1(string hash) {
  if (fVerbose > 0) cout << "calFibreQualityV2::calculate1() with "
                         << "fHash ->" << hash << "<-" << endl;
  fMapConstants.clear();
  string spl = fTagIOVPayloadMap[hash].fBLOB;

  std::vector<char> buffer(spl.begin(), spl.end());
  std::vector<char>::iterator ibuffer = buffer.begin();

  unsigned int header = blob2UnsignedInt(getData(ibuffer));
  if (fVerbose > 0) cout << " header: " << hex << header << dec;
  while (ibuffer != buffer.end()) {
    // ui_id,i_quality,i_lock,i_hasData,thr,eff. The V2 fields are absent.
    constants cq{};
    cq.id = blob2UnsignedInt(getData(ibuffer));
    cq.quality = blob2Int(getData(ibuffer));
    cq.lock = blob2Int(getData(ibuffer));
    cq.hasData = blob2Int(getData(ibuffer));
    cq.threshold = blob2Double(getData(ibuffer));
    cq.efficiency = blob2Double(getData(ibuffer));
    cq.n_masked_ch = 0;
    cq.mean_offset = 0.0;
    cq.set_pe = 0.0;
    cq.masked = 0;
    fMapConstants.insert(make_pair(cq.id, cq));
  }
  if (fVerbose > 0) cout << " inserted " << fMapConstants.size() << " constants" << endl;
  fMapConstantsIt = fMapConstants.begin();
}


// ----------------------------------------------------------------------
string calFibreQualityV2::makeBLOB() {
  stringstream s;
  unsigned int header(0xdeadface);
  s << dumpArray(uint2Blob(header));

  // -- format of fMapConstants
  // chipID => [lock, hasData]
  for (auto it: fMapConstants) {
    s << dumpArray(uint2Blob(it.first));
    s << dumpArray(int2Blob(it.second.quality));
    s << dumpArray(int2Blob(it.second.lock));
    s << dumpArray(int2Blob(it.second.hasData));
    s << dumpArray(int2Blob(it.second.masked));
    s << dumpArray(double2Blob(it.second.threshold));
    s << dumpArray(double2Blob(it.second.efficiency));
    s << dumpArray(int2Blob(it.second.n_masked_ch));
    s << dumpArray(double2Blob(it.second.mean_offset));
    s << dumpArray(double2Blob(it.second.set_pe));
  }
  return s.str();
}


// ----------------------------------------------------------------------
void calFibreQualityV2::printBLOB(string blob, int verbosity) {
  cout << printBLOBString(blob, verbosity) << endl;
}

// ----------------------------------------------------------------------
string calFibreQualityV2::printBLOBString(string blob, int verbosity) {
  // The blob carries no layout flag. A stored payload with the same bytes
  // supplies the schema and hash. makeBLOB() writes the V2 layout, so it
  // does not match an old payload and stays on the printer below.
  for (const auto& it : fTagIOVPayloadMap) {
    if (it.second.fBLOB != blob) continue;
    if (1 == fibreQualityPayloadVersion(it.second.fSchema, it.first)) {
      calFibreQuality legacy;
      return legacy.printBLOBString(blob, verbosity);
    }
    break;
  }

  stringstream s;

  vector<char> buffer(blob.begin(), blob.end());
  vector<char>::iterator ibuffer = buffer.begin();

  unsigned int header = blob2UnsignedInt(getData(ibuffer));
  s << "calFibreQualityV2::printBLOB(string)" << endl;
  s << "   header: " << hex << header << dec << endl;

  int cnt(0);
  while (ibuffer != buffer.end()) {
    uint32_t id = blob2UnsignedInt(getData(ibuffer));
    int quality = blob2Int(getData(ibuffer));
    int lock = blob2Int(getData(ibuffer));
    int hasData = blob2Int(getData(ibuffer));
    int masked = blob2Int(getData(ibuffer));
    double threshold = blob2Double(getData(ibuffer));
    double efficiency = blob2Double(getData(ibuffer));
    int n_masked_ch = blob2Int(getData(ibuffer));
    double mean_offset = blob2Double(getData(ibuffer));
    double set_pe = blob2Double(getData(ibuffer));
    s << "   id = " << setw(3) << id
         << " quality = " << quality
         << " lock = " << lock
         << " hasData = " << hasData
         << " masked = " << masked
         << " threshold = " << threshold
         << " efficiency = " << efficiency
         << " n_masked_ch = " << n_masked_ch
         << " mean_offset = " << mean_offset
         << " set_pe = " << set_pe
         << endl;
    ++cnt;
  }
  s << "calFibreQualityV2::printBLOB(...) printed status for " << cnt << " Asics" << endl;
  return s.str();
}


// ----------------------------------------------------------------------
void calFibreQualityV2::writeCSV(string filename) {
  ofstream OUTS(filename);
  if (!OUTS.is_open()) {
    cout << "calFibreQualityV2::writeCSV> Error, file " + filename + " not opened" << endl;
    return;
  }
  // Same column order as readCSV and the ideal fibre CSV.
  OUTS << "#id, lock, hasData, quality, threshold, efficiency, n_masked_ch, mean_offset, set_pe, masked" << endl;
  OUTS << setprecision(17);
  for (auto it: fMapConstants) {
    const constants& a = it.second;
    OUTS << it.first
         << ", " << a.lock
         << ", " << a.hasData
         << ", " << a.quality
         << ", " << a.threshold
         << ", " << a.efficiency
         << ", " << a.n_masked_ch
         << ", " << a.mean_offset
         << ", " << a.set_pe
         << ", " << a.masked
         << endl;
  }
  OUTS.close();
}

// ----------------------------------------------------------------------
void calFibreQualityV2::readCSV(string filename) {
  ifstream INS(filename);
  if (!INS.is_open()) {
    cout << "calFibreQualityV2::readCSV> Error, file " + filename + " not found" << endl;
    return;
  }
  
  fMapConstants.clear();
  
  string sline;
  while (getline(INS, sline)) {
    if (string::npos == sline.find("#")) {
      vector<string> tokens = split(sline, ',');
      constants a;
      uint32_t id = stoi(tokens[0]);
      a.id = id;
      a.lock = stoi(tokens[1]);
      a.hasData = stoi(tokens[2]);
      a.quality = stoi(tokens[3]);
      a.threshold = stod(tokens[4]);
      a.efficiency = stod(tokens[5]);
      // Columns added after the six-field fibre CSV. A shorter line leaves them at 0.
      a.n_masked_ch = (tokens.size() > 6) ? stoi(tokens[6]) : 0;
      a.mean_offset = (tokens.size() > 7) ? stod(tokens[7]) : 0.0;
      a.set_pe = (tokens.size() > 8) ? stod(tokens[8]) : 0.0;
      // Older CSVs stop at set_pe. A tenth column is masked.
      a.masked = (tokens.size() > 9) ? stoi(tokens[9]) : 0;
      fMapConstants.insert(make_pair(id, a));
    }
  }
  INS.close();
  fMapConstantsIt = fMapConstants.begin();
}

// ----------------------------------------------------------------------
void calFibreQualityV2::writeJSON(string filename) {
  ofstream OUTS(filename);
  if (!OUTS.is_open()) {
    cout << "calFibreQualityV2::writeJSON> Error, file " + filename + " not opened" << endl;
    return;
  }
  json j;
  j["Detector"]["Fibre"] = json::array();
  for (auto it: fMapConstants) {
    const constants& a = it.second;
    json fibre;
    fibre["id"] = it.first;
    fibre["quality"] = a.quality;
    fibre["lock"] = a.lock;
    fibre["hasData"] = a.hasData;
    fibre["masked"] = a.masked;
    fibre["threshold"] = a.threshold;
    fibre["efficiency"] = a.efficiency;
    fibre["n_masked_ch"] = a.n_masked_ch;
    fibre["mean_offset"] = a.mean_offset;
    // detector_status writes set_pe as an integer, e.g. 2.
    if (a.set_pe == static_cast<int>(a.set_pe)) {
      fibre["set_pe"] = static_cast<int>(a.set_pe);
    } else {
      fibre["set_pe"] = a.set_pe;
    }
    j["Detector"]["Fibre"].push_back(fibre);
  }
  OUTS << j.dump(2) << endl;
  OUTS.close();
}

// ----------------------------------------------------------------------
void calFibreQualityV2::readJSON(string filename) {
  ifstream INS(filename);
  if (!INS.is_open()) {
    cout << "calFibreQualityV2::readJSON> Error, file " + filename + " not found" << endl;
    return;
  }
  json j;
  INS >> j;
  INS.close();

  const json* fibres = nullptr;
  if (j.is_array()) {
    fibres = &j;
  } else if (j.contains("Detector") && j["Detector"].contains("Fibre") && j["Detector"]["Fibre"].is_array()) {
    fibres = &j["Detector"]["Fibre"];
  } else if (j.contains("Fibre") && j["Fibre"].is_array()) {
    fibres = &j["Fibre"];
  }
  if (!fibres) {
    cout << "calFibreQualityV2::readJSON> Error, no Fibre array in " << filename << endl;
    return;
  }

  fMapConstants.clear();
  for (const auto& fibre : *fibres) {
    constants a{};
    a.id = fibre.at("id").get<uint32_t>();
    a.quality = fibre.at("quality").get<int>();
    a.lock = fibre.at("lock").get<int>();
    a.hasData = fibre.at("hasData").get<int>();
    a.masked = fibre.contains("masked") ? fibre.at("masked").get<int>() : 0;
    a.threshold = fibre.at("threshold").get<double>();
    a.efficiency = fibre.at("efficiency").get<double>();
    a.n_masked_ch = fibre.at("n_masked_ch").get<int>();
    a.mean_offset = fibre.at("mean_offset").get<double>();
    a.set_pe = fibre.at("set_pe").get<double>();
    fMapConstants.insert(make_pair(a.id, a));
  }
  fMapConstantsIt = fMapConstants.begin();
  if (fVerbose > 0) cout << "calFibreQualityV2::readJSON> read " << fMapConstants.size()
                         << " ASICs from " << filename << endl;
}
