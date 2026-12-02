#include "calCablingMap.hh"

#include "cdbUtil.hh"

#include <fstream>
#include <iostream>
#include <sstream>

#include <nlohmann/json.hpp>

using namespace std;

// ----------------------------------------------------------------------
calCablingMap::calCablingMap() {
  resetAsicTables();
}

calCablingMap::calCablingMap(cdbAbs *db) : calAbs(db) {
  resetAsicTables();
}


// ----------------------------------------------------------------------
void calCablingMap::resetAsicTables() {
  for (int type = PIXEL; type <= GENERIC; ++type) fAsicToGlobal[type].fill(-1);
}

void calCablingMap::buildInverse() {
  resetAsicTables();
  for (const auto& section : fMapConstants) {
    if (section.first < PIXEL || section.first > GENERIC) continue;
    auto& table = fAsicToGlobal[section.first];
    for (const auto& entry : section.second) {
      unsigned int asicid = entry.second.asicid;
      if (asicid >= kAsicSlots) continue;
      int& slot = table[asicid];
      if (slot < 0) slot = static_cast<int>(entry.second.globalchipid);
    }
  }
}

// ----------------------------------------------------------------------
int calCablingMap::globalFromAsic(int type, unsigned int asicid) const {
  if (asicid >= kAsicSlots) return -1;
  return fAsicToGlobal[type][asicid];
}

// ----------------------------------------------------------------------
unsigned int calCablingMap::asicFromGlobal(int type, unsigned int globalchipid) const {
  auto section = fMapConstants.find(type);
  if (section == fMapConstants.end()) return globalchipid;
  auto it = section->second.find(globalchipid);
  return it == section->second.end() ? globalchipid : it->second.asicid;
}


// ----------------------------------------------------------------------
int calCablingMap::getPixelGlobalChipID(unsigned int asicid) const {
  return globalFromAsic(PIXEL, asicid);
}
unsigned int calCablingMap::getPixelASICID(unsigned int globalchipid) const {
  return asicFromGlobal(PIXEL, globalchipid);
}
int calCablingMap::getFibreGlobalChipID(unsigned int asicid) const {
  return globalFromAsic(FIBRE, asicid);
}
unsigned int calCablingMap::getFibreASICID(unsigned int globalchipid) const {
  return asicFromGlobal(FIBRE, globalchipid);
}
int calCablingMap::getTileGlobalChipID(unsigned int asicid) const {
  return globalFromAsic(TILE, asicid);
}
unsigned int calCablingMap::getTileASICID(unsigned int globalchipid) const {
  return asicFromGlobal(TILE, globalchipid);
}
int calCablingMap::getGenericGlobalChipID(unsigned int asicid) const {
  return globalFromAsic(GENERIC, asicid);
}
unsigned int calCablingMap::getGenericASICID(unsigned int globalchipid) const {
  return asicFromGlobal(GENERIC, globalchipid);
}


// ----------------------------------------------------------------------
bool calCablingMap::getNextID(TYPE type, unsigned int &ID) {
  if (fMapConstants.size() < 1) {
    cout << "calCablingMap::getNextID> ERROR: no constants loaded. Did you set a runnumber in Mu3eConditions?"
         << endl;
    ID = 999999;
    return false;
  }

  switch (type) {
    case PIXEL:
      if (fMapConstantsPixelIt == fMapConstants[PIXEL].end()) {
        fMapConstantsPixelIt = fMapConstants[PIXEL].begin();
        ID = 999999;
        return false;
      }
      ID = fMapConstantsPixelIt->first;
      break;
    case FIBRE:
      if (fMapConstantsFibreIt == fMapConstants[FIBRE].end()) {
        fMapConstantsFibreIt = fMapConstants[FIBRE].begin();
        ID = 999999;
        return false;
      }
      ID = fMapConstantsFibreIt->first;
      break;
    case TILE:
      if (fMapConstantsTileIt == fMapConstants[TILE].end()) {
        fMapConstantsTileIt = fMapConstants[TILE].begin();
        ID = 999999;
        return false;
      }
      ID = fMapConstantsTileIt->first;
      break;
    case GENERIC:
      if (fMapConstantsGenericIt == fMapConstants[GENERIC].end()) {
        fMapConstantsGenericIt = fMapConstants[GENERIC].begin();
        ID = 999999;
        return false;
      }
      ID = fMapConstantsGenericIt->first;
      break;
  }
  return true;
}


// ----------------------------------------------------------------------
calCablingMap::calCablingMap(cdbAbs *db, string tag) : calAbs(db, tag) {
  resetAsicTables();
  cout << "calPixelCablingMap created and registered with tag ->" << fTag << "<-"
       << endl;
}


// ----------------------------------------------------------------------
calCablingMap::~calCablingMap() {
  fMapConstants.clear();
  cout << "this is the end of calPixelCablingMap with tag ->" << fTag << "<-" << endl;
}


// ----------------------------------------------------------------------
void calCablingMap::calculate(string hash) {
  if (fVerbose > 0) cout << "calPixelCablingMap::calculate() with "
       << "fHash ->" << hash << "<-"
       << endl;
  fMapConstants.clear();
  string spl = fTagIOVPayloadMap[hash].fBLOB;

  std::vector<char> buffer(spl.begin(), spl.end());
  std::vector<char>::iterator ibuffer = buffer.begin();

  unsigned int header = blob2UnsignedInt(getData(ibuffer));
  if (fVerbose > 0) cout << "calPixelCablingMap header: " << hex << header << dec << endl;

  while (ibuffer != buffer.end()) {
    int type = blob2Int(getData(ibuffer));
    unsigned int asicid = blob2UnsignedInt(getData(ibuffer));
    unsigned int globalchipid = blob2UnsignedInt(getData(ibuffer));
    std::map<int, int> links;
    int nlink = blob2Int(getData(ibuffer));
    for (int i = 0; i < nlink; i++) {
      int det = blob2Int(getData(ibuffer));
      int off = blob2Int(getData(ibuffer));
      links[det] = off;
    }
    constants a;
    a.type = type;
    a.asicid = asicid;
    a.globalchipid = globalchipid;
    a.links = links;
    fMapConstants[type].insert(make_pair(globalchipid, a));
  }

  // -- set iterator over all constants to the start of the map
  fMapConstantsPixelIt = fMapConstants[PIXEL].begin();
  fMapConstantsFibreIt = fMapConstants[FIBRE].begin();
  fMapConstantsTileIt = fMapConstants[TILE].begin();
  fMapConstantsGenericIt = fMapConstants[GENERIC].begin();
  buildInverse();
}


// ----------------------------------------------------------------------
void calCablingMap::printBLOB(string sblob, int verbosity) {
  cout << printBLOBString(sblob, verbosity) << endl;
}

// ----------------------------------------------------------------------
string calCablingMap::printBLOBString(string sblob, int verbosity) {
  stringstream ss;

  vector<char> buffer(sblob.begin(), sblob.end());
  std::vector<char>::iterator ibuffer = buffer.begin();

  unsigned int header = blob2UnsignedInt(getData(ibuffer));
  ss << "calPixelCablingMap::printBLOB(string," << verbosity << ")" << endl;
  ss << "   header: " << hex << header << dec << endl;
  if (0xdeadface != header) {
    ss << "XXXXX ERRROR in calPixelCablingMap::printBLOB> header is wrong. Something is really messed up!" << endl;
  }

  auto remaining = [&]() {
    return static_cast<size_t>(distance(ibuffer, buffer.end()));
  };
  int nentries(0);
  while (remaining() >= 32) {
    int type = blob2Int(getData(ibuffer));
    unsigned int asicid = blob2UnsignedInt(getData(ibuffer));
    unsigned int globalchipid = blob2UnsignedInt(getData(ibuffer));
    int nlink = blob2Int(getData(ibuffer));
    if (nlink < 0 || remaining() < static_cast<size_t>(nlink) * 16) {
      ss << "XXXXX ERROR truncated links for globalchipid " << globalchipid << endl;
      break;
    }
    ++nentries;
    if (verbosity > 0) {
      ss << "   type " << type
         << " asicid " << asicid
         << " globalchipid " << globalchipid
         << " nlink " << nlink;
      for (int i = 0; i < nlink; ++i) {
        int det = blob2Int(getData(ibuffer));
        int off = blob2Int(getData(ibuffer));
        ss << " [" << det << "," << off << "]";
      }
      ss << endl;
    } else {
      for (int i = 0; i < nlink; ++i) {
        getData(ibuffer);
        getData(ibuffer);
      }
    }
  }
  if (remaining() != 0) {
    ss << "XXXXX ERROR " << remaining() << " trailing bytes" << endl;
  }
  ss << "calCablingMap with " << nentries << " entries" << endl;
  return ss.str();
}


// ----------------------------------------------------------------------
string calCablingMap::makeBLOB() {
  stringstream s;
  unsigned int header(0xdeadface);
  s << dumpArray(uint2Blob(header));

  for (auto& section : fMapConstants) {
    for (auto& it : section.second) {
      constants a = it.second;
      s << dumpArray(uint2Blob(a.type));
      s << dumpArray(uint2Blob(a.asicid));
      s << dumpArray(uint2Blob(a.globalchipid));
      s << dumpArray(int2Blob(static_cast<int>(a.links.size())));
      for (auto link : a.links) {
        s << dumpArray(int2Blob(link.first));
        s << dumpArray(int2Blob(link.second));
      }
    }
  }
  return s.str();
}


// ----------------------------------------------------------------------
string calCablingMap::makeBLOB(const std::map<unsigned int, std::vector<double>>&) {
  return makeBLOB();
}


// ----------------------------------------------------------------------
void calCablingMap::readJson(string filename) {
  ifstream INS(filename);
  if (!INS.is_open()) {
    cout << "calCablingMap::readJson> Error, file " << filename << " not found" << endl;
    return;
  }

  nlohmann::json doc;
  try {
    doc = nlohmann::json::parse(INS);
  } catch (const nlohmann::json::exception& e) {
    cout << "calCablingMap::readJson> Error parsing " << filename << ": " << e.what() << endl;
    return;
  }
  INS.close();

  fMapConstants.clear();
  auto loadSection = [&](const char* key, int sectionType) {
    if (!doc.contains(key) || !doc[key].is_array()) return;
    for (const auto& el : doc[key]) {
      if (!el.is_object()) continue;
      constants a;
      a.type = el.value("type", sectionType);
      a.asicid = el.value("asicid", 0u);
      a.globalchipid = el.value("globalchipid", a.asicid);
      if (el.contains("links") && el["links"].is_array()) {
        for (const auto& link : el["links"]) {
          if (!link.is_object() || !link.contains("det") || !link.contains("off")) continue;
          a.links[link["det"].get<int>()] = link["off"].get<int>();
        }
      }
      fMapConstants[a.type].insert(make_pair(a.globalchipid, a));
    }
  };
  loadSection("pixel", PIXEL);
  loadSection("fibre", FIBRE);
  loadSection("tile", TILE);
  loadSection("generic", GENERIC);

  fMapConstantsPixelIt = fMapConstants[PIXEL].begin();
  fMapConstantsFibreIt = fMapConstants[FIBRE].begin();
  fMapConstantsTileIt = fMapConstants[TILE].begin();
  fMapConstantsGenericIt = fMapConstants[GENERIC].begin();
  buildInverse();
}
