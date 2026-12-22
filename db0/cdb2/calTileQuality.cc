#include "calTileQuality.hh"

#include "cdbUtil.hh"

#include <iostream>
#include <fstream>
#include <sstream>
#include <cctype>
#include <algorithm>

#include <nlohmann/json.hpp>

using namespace std;
using json = nlohmann::ordered_json;

// Overview JSON may omit later flags. A missing or null key is 0.
static int jsonFlagOrZero(const json& value, const char* key) {
  if (!value.contains(key) || !value[key].is_number()) return 0;
  return value[key].get<int>();
}

// ----------------------------------------------------------------------
calTileQuality::calTileQuality(cdbAbs *db) : calAbs(db) {
}


// ----------------------------------------------------------------------
bool calTileQuality::getNextID(uint32_t &ID) {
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
calTileQuality::calTileQuality(cdbAbs *db, string tag) : calAbs(db, tag) {
  if (0) cout << "calTileQuality created and registered with tag ->" << fTag << "<-"
       << endl;
}


// ----------------------------------------------------------------------
calTileQuality::~calTileQuality() {
  fMapConstants.clear();
  if (fVerbose > 0) cout << "this is the end of calTileQuality with tag ->" << fTag << "<-" << endl;
}


// ----------------------------------------------------------------------
calTileQuality::Status calTileQuality::getChannelQuality(uint32_t id) {
  if (fMapConstants.find(id) == fMapConstants.end()) {
    return ChannelNotFound;
  }
  return static_cast<Status>(fMapConstants[id].quality);
}


// ----------------------------------------------------------------------
void calTileQuality::calculate(string hash) {
  if (fVerbose > 0) cout << "calTileQuality::calculate() with "  << "fHash ->" << hash << "<-";
  fMapConstants.clear();
  string spl = fTagIOVPayloadMap[hash].fBLOB;

  std::vector<char> buffer(spl.begin(), spl.end());
  std::vector<char>::iterator ibuffer = buffer.begin();

  unsigned int header = blob2UnsignedInt(getData(ibuffer));
  if (fVerbose > 0) cout << " header: " << hex << header << dec;
  while (ibuffer != buffer.end()) {
    constants cq;
    cq.id = blob2UnsignedInt(getData(ibuffer));
    cq.quality = blob2Int(getData(ibuffer));
    fMapConstants.insert(make_pair(cq.id, cq));
  }
  if (fVerbose > 0) cout << " inserted " << fMapConstants.size() << " constants" << endl;

  // -- set iterator over all constants to the start of the map
  fMapConstantsIt = fMapConstants.begin();
}


// ----------------------------------------------------------------------
string calTileQuality::makeBLOB() {
  stringstream s;
  unsigned int header(0xdeadface);
  s << dumpArray(uint2Blob(header));

  // -- format of fMapConstants
  // chipID => [quality]
  for (auto it: fMapConstants) {
    s << dumpArray(uint2Blob(it.first));
    s << dumpArray(int2Blob(it.second.quality));
  }
  if (fVerbose > 0) cout << "calTileQuality::makeBLOB> made BLOB with " << fMapConstants.size() << " tiles" << endl;
  return s.str();
}


// ----------------------------------------------------------------------
void calTileQuality::printBLOB(std::string blob, int verbosity) {
  cout << printBLOBString(blob, verbosity) << endl;
}

// ----------------------------------------------------------------------
string calTileQuality::printBLOBString(std::string blob, int verbosity) {
  stringstream ss;

  std::vector<char> buffer(blob.begin(), blob.end());
  std::vector<char>::iterator ibuffer = buffer.begin();

  unsigned int header = blob2UnsignedInt(getData(ibuffer));
  ss << "calTileQuality::printBLOB(string)" << endl;
  ss << "   header: " << hex << header << dec << endl;

  int cnt(0);
  while (ibuffer != buffer.end()) {
    uint32_t id = blob2UnsignedInt(getData(ibuffer));
    Status status = static_cast<Status>(blob2Int(getData(ibuffer)));
    if (verbosity > 0) {
      if (status == Good) {
        ++cnt;
        ss << "   id = " << id
           << " quality = " << status
           << endl;
      }
    } else if (verbosity < 0) {
      if (status != Good) {
        ++cnt;
        ss << "   id = " << id
           << " quality = " << status
           << endl;
      }
    } else {
      ++cnt;
      ss << "   id = " << id
         << " quality = " << status
         << endl;
    }
  }
  string tileType("all");
  if (verbosity < 0) {
    tileType = "not good";
  } else if (verbosity > 0) {
    tileType = "good";
  }
  ss << "calTileQuality::printBLOB(...) printed status for " << cnt  << " tiles " << "(" << tileType << ")" << endl;
  return ss.str();
}


// ----------------------------------------------------------------------
void calTileQuality::writeJSON(string filename) {
  string spl("");
  ofstream OUT(filename);
  json j;
  j["Run_number"] = fRunNumber;
  for (auto it: fMapConstants) {
    uint32_t tileID = it.first;
    int quality = it.second.quality;
    j[to_string(tileID)] = {
      {"tileID", tileID},
      {"Good", (quality == calTileQuality::Good) ? 1 : 0},
      {"Dead", (quality == calTileQuality::Dead) ? 1 : 0},
      {"Noisy", (quality == calTileQuality::Noisy) ? 1 : 0},
      {"Masked", (quality == calTileQuality::Masked) ? 1 : 0},
      {"Desync", (quality == calTileQuality::Desync) ? 1 : 0}
    };
  }
  OUT << j.dump(2);
  OUT.close();
}

// ----------------------------------------------------------------------
void calTileQuality::readJSON(string filename) {
  json j;
  ifstream INS(filename);
  j = json::parse(INS);
  fMapConstants.clear();
  // detector_status_runXX.json: Detector.Tile[{id, quality}, ...]
  if (j.contains("Detector") && j["Detector"].contains("Tile") && j["Detector"]["Tile"].is_array()) {
    for (const auto& tile : j["Detector"]["Tile"]) {
      constants a;
      a.id = tile.at("id").get<uint32_t>();
      a.quality = tile.at("quality").get<int>();
      fMapConstants.insert(make_pair(a.id, a));
    }
    cout << "calTileQuality::readJSON> read " << fMapConstants.size() << " tiles" << endl;
    fMapConstantsIt = fMapConstants.begin();
    return;
  }
  for (auto& [key, value] : j.items()) {
    constants a;
    // -- check if value is an object (new format) or a number (old format)
    if (value.is_object()) {
      // -- new format: {"tileID": 1, "Good": 0, "Dead": 0, "Noisy": 0, "Masked": 0, "Desync": 0}
      a.id = value["tileID"];
      int iGood = jsonFlagOrZero(value, "Good");
      int iDead = jsonFlagOrZero(value, "Dead");
      int iNoisy = jsonFlagOrZero(value, "Noisy");
      int iMasked = jsonFlagOrZero(value, "Masked");
      int iDesync = jsonFlagOrZero(value, "Desync");
      if (1 == iGood) {
        a.quality = Status::Good;
      } else if (1 == iNoisy) {
        a.quality = Status::Noisy;
      } else if (1 == iDead) {
        a.quality = Status::Dead;
      } else if (1 == iMasked) {
        a.quality = Status::Masked;
      } else if (1 == iDesync) {
        a.quality = Status::Desync;
      } else {
        a.quality = Status::ChannelNotFound;
      }
      int cntFlags(0); 
      if (0 != iGood) ++cntFlags;  
      if (0 != iNoisy) ++cntFlags;  
      if (0 != iDead) ++cntFlags;  
      if (0 != iMasked) ++cntFlags;  
      if (0 != iDesync) ++cntFlags;  
      if (cntFlags > 1) {
        a.quality = Status::ChannelNotFound;
      }
    } else if (value.is_number()) {
      if (key == "Run_number") {
        fRunNumber = value.get<int>();
        continue;
      }
      // -- old format: just a number
      // -- key is already a string from json.items()
      if (key.empty()) {
        continue;  // Skip empty keys silently
      }
      // -- Check if key is numeric before converting (skip metadata keys like "Run_number")
      bool isNumeric = !key.empty() && all_of(key.begin(), key.end(), [](char c) { return isdigit(c); });
      if (!isNumeric) {
        continue;  // Skip non-numeric keys silently (they're likely metadata)
      }
      try {
        a.id = stoi(key);
      } catch (const std::invalid_argument& e) {
        continue;  // Skip invalid keys silently
      } catch (const std::out_of_range& e) {
        cerr << "calTileQuality::readJSON> Key out of range: " << key << endl;
        continue;
      }
      a.quality = static_cast<Status>(value.get<int>());
    } else {
      // -- unexpected format
      cerr << "calTileQuality::readJSON> Unexpected format for key: " << key << endl;
      continue;
    }
    fMapConstants.insert(make_pair(a.id, a));
  }
  cout << "calTileQuality::readJSON> read " << fMapConstants.size() << " tiles" << endl;
  // -- set iterator over all constants to the start of the map
  fMapConstantsIt = fMapConstants.begin();
}
