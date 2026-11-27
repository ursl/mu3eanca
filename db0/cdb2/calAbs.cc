#include "calAbs.hh"

#include "base64.hh"
#include "cdbUtil.hh"

#include <chrono>
#include <iostream>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <vector>


using namespace std;

// ----------------------------------------------------------------------
calAbs::calAbs(cdbAbs *db) : fDB(db), fTag("unset"), fError("unset") {
}


// ----------------------------------------------------------------------
calAbs::calAbs(cdbAbs *db, string tag) :
  fDB(db), fTag(tag) {
}



// ----------------------------------------------------------------------
calAbs::~calAbs() {
  //cout << "this is the end of calAbs with tag = " << fTag  << endl;
}


// ----------------------------------------------------------------------
int calAbs::runFromHash(std::string hash) {
  string::size_type pos = hash.rfind("_iov_") + 5;
  if (pos == string::npos) {
    cout << "calAbs::runFromHash> ERROR: hash " << hash << " does not contain _iov_" << endl;
    return -1;
  }
  string iovstr = hash.substr(pos);
  int iov = stoi(iovstr);
  return iov;
}

// ----------------------------------------------------------------------
void calAbs::update(string hash) {
  if (!fDB) {
    cout << "ERROR: no database handle provided" << endl;
    return;
  }

  if (fVerbose > 4) cout << "calAbs::update() hash = " << hash << endl;

  if (fTagIOVPayloadMap.find(hash) == fTagIOVPayloadMap.end()) {
    if (fVerbose > 2) cout << "calAbs::getPayload(" << hash
                             << ") not cached, retrieve from DB"
                             << endl;
    auto tbegin = std::chrono::high_resolution_clock::now();
    payload pl = fDB->getPayload(hash);
    auto tend = std::chrono::high_resolution_clock::now();
    if (fPrintTiming) cout << chrono::duration_cast<chrono::microseconds>(tend-tbegin).count()
                             << "us ::timing::" << hash << " getpayload"
                             << endl;

    fTagIOVPayloadMap.insert(make_pair(hash, pl));
    fIovRun = runFromHash(hash);
    calculate(hash);
    fHash = hash;
  } else {
    if (fVerbose > 4) cout << "calAbs::getPayload(" << hash
                             << ") cached."
                             << endl;
  }
  if (hash != fHash) {
    fIovRun = runFromHash(hash);
    calculate(hash);
  }
}

// ----------------------------------------------------------------------
void calAbs::readPayloadFromFile(string hash, string dir) {
  // -- check whether this payload is stored already and delete if found
  if (fTagIOVPayloadMap.find(hash) == fTagIOVPayloadMap.end()) {
    // -- not found, do nothing
  } else {
    // -- found, delete it
    fTagIOVPayloadMap.erase(hash);
  }

  // -- initialize with default
  std::stringstream sspl;
  sspl << "(calAbs>  hash = " << hash
       << " not found)";
  payload pl;
  pl.fComment = sspl.str();

  // -- read payload: try tag/block subdir first, then flat fallback
  ifstream INS;
  string subpath = payloadSubPathFromHash(hash);
  string filename = dir + "/" + subpath;
  INS.open(filename);
  if (INS.fail() && subpath != hash) {
    filename = dir + "/" + hash;
    INS.clear();
    INS.open(filename);
  }
  if (INS.fail()) {
    cout << "calAbs::readPayloadFromFile> Error failed to open ->" << filename << "<-" << endl;
    fError = "Error: file not found";
    return;
  }

  std::stringstream buffer;
  buffer << INS.rdbuf();
  INS.close();
  fPayloadString = buffer.str();
  pl.fHash    = hash;
  pl.fComment = jsonGetString(fPayloadString, "comment");
  pl.fSchema  = jsonGetString(fPayloadString, "schema");
  string link = payloadLinkTarget(fPayloadString);
  if (!link.empty() && link != hash) {
    // `dir` is whatever the caller opened the source file from: the block
    // directory (.../TAG/0024/), the tag directory, or the payloads root.
    // The target lives in its own block under the same tag.
    string tsub = payloadSubPathFromHash(link);
    string srcDir = filename;
    string::size_type slash = srcDir.find_last_of('/');
    srcDir = (slash == string::npos) ? string(".") : srcDir.substr(0, slash);
    auto parent = [](string p) {
      while (!p.empty() && p.back() == '/') p.pop_back();
      string::size_type s = p.find_last_of('/');
      if (s == string::npos) return string(".");
      if (s == 0) return string("/");
      return p.substr(0, s);
    };
    string tagDir = parent(srcDir);
    string payloadsRoot = parent(tagDir);
    string::size_type rel = tsub.find('/');
    vector<string> candidates;
    if (rel != string::npos) {
      candidates.push_back(pathJoin(tagDir, tsub.substr(rel + 1)));
    }
    candidates.push_back(pathJoin(payloadsRoot, tsub));
    candidates.push_back(pathJoin(dir, tsub));
    candidates.push_back(pathJoin(dir, link));
    candidates.push_back(pathJoin(srcDir, link));
    string targetJson;
    for (const string& cand : candidates) {
      ifstream TGT(cand);
      if (!TGT) continue;
      std::stringstream tbuf;
      tbuf << TGT.rdbuf();
      targetJson = tbuf.str();
      if (!targetJson.empty()) break;
    }
    if (targetJson.empty() || !payloadLinkTarget(targetJson).empty()) {
      cout << "calAbs::readPayloadFromFile> symlink target missing or chained: "
           << link << endl;
      fError = "Error: symlink target missing or chained";
      pl.fComment = fError + " " + link;
      pl.fBLOB.clear();
    } else {
      pl.fBLOB = base64_decode(jsonGetString(targetJson, "BLOB"));
      pl.fLink = link;
    }
  } else {
    pl.fBLOB = base64_decode(jsonGetString(fPayloadString, "BLOB"));
  }

  fTagIOVPayloadMap.insert(make_pair(hash, pl));
  if (fVerbose > 0) cout << "calAbs::readPayloadFromFile() Inserted "
                           << " hash ->" << hash << "<-"
                           << " blob.size() = " << pl.fBLOB.size()
                           << " into fTagIOVPayloadMap"
                           << endl;
}


// ----------------------------------------------------------------------
void calAbs::writePayloadToFile(string hash, string dir) {

  payload pl = fTagIOVPayloadMap[hash];
  pl.fDate = timeStamp();
  stringstream sstr;
  sstr << pl.json();
  // sstr << "{ \"hash\" : \"" << hash << "\", ";
  // sstr << "\"comment\" : " << pl.fComment << "\", ";
  // sstr << "\"schema\" : " << pl.fSchema << "\", ";
  // sstr << "\"date\" : " << pl.fDate << "\", ";
  // sstr << "\"BLOB\" : \"" << base64_encode(pl.fBLOB) << "\" }" << endl;

  string subpath = payloadSubPathFromHash(hash);
  string filepath = dir + "/" + subpath;
  string::size_type lastSlash = subpath.rfind("/");
  if (lastSlash != string::npos) {
    string parentDir = dir + "/" + subpath.substr(0, lastSlash);
    system(string("mkdir -p " + parentDir).c_str());
  }
  cout << "calAbs::writePayloadToFile> writing payload to " << filepath << endl;
  ofstream JS;
  JS.open(filepath);
  if (JS.fail()) {
    cout << "calAbs::writePayloadToFile> Error failed to open "
         << filepath << endl;
  }
  JS << sstr.str();
  JS.close();

}


// ----------------------------------------------------------------------
void calAbs::writePayloadToFile(string hash, string dir, payload &pl) {

  pl.fDate = timeStamp();
  stringstream sstr;
  sstr << pl.json();
  // sstr << "{ \"hash\" : \"" << hash << "\", \"comment\" : ";
  // sstr << "\"" << pl.fComment << "\", ";
  // sstr << "\"BLOB\" : \"" << base64_encode(pl.fBLOB) << "\" }" << endl;

  string subpath = payloadSubPathFromHash(hash);
  string filepath = dir + "/" + subpath;
  string::size_type lastSlash = subpath.rfind("/");
  if (lastSlash != string::npos) {
    string parentDir = dir + "/" + subpath.substr(0, lastSlash);
    system(string("mkdir -p " + parentDir).c_str());
  }
  ofstream JS;
  JS.open(filepath);
  if (JS.fail()) {
    cout << "calAbs::writePayloadToFile> Error failed to open " << filepath << endl;
  }
  JS << sstr.str();
  JS.close();

}


// ----------------------------------------------------------------------
void calAbs::insertPayload(string hash, payload pl) {
  if (fTagIOVPayloadMap.find(hash) == fTagIOVPayloadMap.end()) {
    fTagIOVPayloadMap.insert(make_pair(hash, pl));
    fIovRun = runFromHash(hash);
    calculate(hash);
    fHash = hash;
    cout << "hash ->" << hash << "<- inserted into fTagIOVPayloadMap" << endl;
  } else {
    cout << "hash ->" << hash << "<- already in fTagIOVPayloadMap" << endl;
  }
}
