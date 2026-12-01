#include "calCablingMap.hh"

#include "cdbUtil.hh"

#include <iostream>
#include <sstream>

using namespace std;

// ----------------------------------------------------------------------
calCablingMap::calCablingMap(cdbAbs *db) : calAbs(db) {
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
    unsigned int ascicid = blob2UnsignedInt(getData(ibuffer));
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
    a.ascicid = ascicid;
    a.globalchipid = globalchipid;
    a.links = links;
    fMapConstants[type].insert(make_pair(globalchipid, a));
  }

  // -- set iterator over all constants to the start of the map
  fMapConstantsPixelIt = fMapConstants[PIXEL].begin();
  fMapConstantsFibreIt = fMapConstants[FIBRE].begin();
  fMapConstantsTileIt = fMapConstants[TILE].begin();
  fMapConstantsGenericIt = fMapConstants[GENERIC].begin();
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

  string summary("calPixelCablingMap ");
  int nsensors(0);
  while (ibuffer != buffer.end()) {
    ++nsensors;
    // -- offline chipID
    unsigned int sensor = blob2UnsignedInt(getData(ibuffer));
    // -- offsetA
    unsigned int offsetA = blob2UnsignedInt(getData(ibuffer));
    // -- offsetB
    unsigned int offsetB = blob2UnsignedInt(getData(ibuffer));
    // -- offsetC
    unsigned int offsetC = blob2UnsignedInt(getData(ibuffer));
    // -- offsetM
    unsigned int offsetM = blob2UnsignedInt(getData(ibuffer));
    if (verbosity > 0) ss << "   sensor offsetA/offsetB/offsetC/offsetM = "
                          << sensor << "/" <<  offsetA << "/" << offsetB << "/" << offsetC << "/" << offsetM
                          << endl;
  }
  if (0 == verbosity) {
    ss << summary << " with " << nsensors << " sensors" << endl;
  }
  return ss.str();
}


// ----------------------------------------------------------------------
string calCablingMap::makeBLOB() {
  stringstream s;
  unsigned int header(0xdeadface);
  s << dumpArray(uint2Blob(header));

  for (auto it: fMapConstants[PIXEL]) {
    constants a = it.second;
    s << dumpArray(uint2Blob(a.type));
    s << dumpArray(uint2Blob(a.ascicid));
    s << dumpArray(uint2Blob(a.globalchipid));
    s << dumpArray(int2Blob(a.links.size()));
    for (auto link: a.links) {
      s << dumpArray(int2Blob(link.first));
      s << dumpArray(int2Blob(link.second));
    }
  }
  return s.str();
}


// ----------------------------------------------------------------------
string calCablingMap::makeBLOB(const std::map<unsigned int, std::vector<double>>&) {
  return makeBLOB();
}


// ----------------------------------------------------------------------
string calCablingMap::readJson(string filename) {
  string spl("");
  ifstream INS(filename);
  if (!INS.is_open()) {
    return "calCablingMap::readJson> Error, file " + filename + " not found";
  }

  string sline;
  while (getline(INS, sline)) {
    spl += sline;
  }
  INS.close();

  // FIXME migrate to NON-BSONCXX code
  // -- iterate over the elements in a bson document
  // bsoncxx::document::value doc = bsoncxx::from_json(spl.c_str());
  // for (element ele : doc.view()) {
  //   std::string_view index{ele.key().to_string()};
  //   unsigned int online, sensor;
  //   // cout << "index = " << index
  //   //      << " online = " << ele["online"].get_string().value.to_string() //.value
  //   //      << " sensor = " << ele["sensor"].get_string().value.to_string() //.value
  //   //      << endl;
  //   online = ::stoi(ele["online"].get_string().value.to_string());
  //   sensor = ::stoi(ele["sensor"].get_string().value.to_string());
  //   fMapConstants.insert(make_pair(sensor, online));
  // }
  // -- set iterator over all constants to the start of the map
  fMapConstantsPixelIt = fMapConstants[PIXEL].begin();
  fMapConstantsFibreIt = fMapConstants[FIBRE].begin();
  fMapConstantsTileIt = fMapConstants[TILE].begin();
  fMapConstantsGenericIt = fMapConstants[GENERIC].begin();

  return spl;
}
