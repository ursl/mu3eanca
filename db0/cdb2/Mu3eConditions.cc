#include "cdbAbs.hh"
#include "cdbUtil.hh"

#include "Mu3eConditions.hh"
#include "Mu3eCalFactory.hh"

#include "calAbs.hh"

#include <iostream>
#include <algorithm>    // std::find
#include <chrono>
#include <string>
#include <vector>
#include <map>
#include <sstream>


using namespace std;

Mu3eConditions* Mu3eConditions::fInstance = 0;

// ----------------------------------------------------------------------
Mu3eConditions* Mu3eConditions::instance(std::string gt, cdbAbs *db) {
  if (0 == fInstance) {
    fInstance = new Mu3eConditions(gt, db);
  }

  if (gt != "unset" && gt != fInstance->fGT) {
    cout << "Mu3eConditions::instance(" << gt<< ", " << (db? db->getName(): "no DB")
         << ") called with global tag different from the initial one."
         << endl;
    cout << "This is a mistake. You will get the one and only Mu3eConditions::instance("
         << fInstance->fGT << ", " << fInstance->fDB->getName() << ")"
         << endl;
  }
  if (db && db->getName() != fInstance->fDB->getName()) {
    cout << "Mu3eConditions::instance(" << gt<< ", " << (db? db->getName(): "no DB")
         << ") called with different database."
         << endl;
    cout << "This is a mistake. You will get the one and only Mu3eConditions::instance("
         << fInstance->fGT << ", " << fInstance->fDB->getName() << ")"
         << endl;
  }
  return fInstance;
}


// ----------------------------------------------------------------------
Mu3eConditions::Mu3eConditions(std::string gt, cdbAbs *db) : fDB(db), fGT(gt) {

  if (fDB) {
    fGlobalTags = fDB->readGlobalTags();
    fTags       = fDB->readTags(fGT);
    fIOVs       = fDB->readIOVs(fTags);
  } else {
    // -- safe guard to keep Mu3eConditions::setRunNumber free of DB checks in mu3e code
    return;
  }

  cout << "Mu3eConditions::Mu3eConditions(" << fGT
  << ", " << (fDB? fDB->getName(): "no DB")
  << ")" << endl;

  // -- setup basic classes
  int verbose(0);
  calAbs *cal(0);
  cout << "Mu3eConditions::Mu3eConditions> creating basic classes" << endl;

  // FIXME walk fTags and create only those contained in there
  cal = createClass("cablingmap_");
  if (cal) cal->setVerbosity(verbose);

  cal = createClass("detsetupv1_");
  if (cal) cal->setVerbosity(verbose);

  //cal = createClass("eventstuffv2_");
  //if (cal) cal->setVerbosity(verbose);

  cal = createClass("eventstuffv3_");
  if (cal) cal->setVerbosity(verbose);

  cal = createClass("fibrealignment_");
  if (cal) cal->setVerbosity(verbose);
  //cal = createClass("fibrequality_");
  //if (cal) cal->setVerbosity(verbose);
  cal = createClass("fibrequalityv2_");
  if (cal) cal->setVerbosity(verbose);

  cal = createClass("mppcalignment_");
  if (cal) cal->setVerbosity(verbose);

  cal = createClass("pixelalignment_");
  if (cal) cal->setVerbosity(verbose);
  cal = createClass("pixelefficiency_");
  if (cal) cal->setVerbosity(verbose);
  cal = createClass("pixelmask_");
  if (cal) cal->setVerbosity(verbose);
  //cal = createClass("pixelqualitylm_");
  //if (cal) cal->setVerbosity(verbose);
  cal = createClass("pixelqualitylmv2_");
  if (cal) cal->setVerbosity(verbose);
  cal = createClass("pixeltimecalibration_");
  if (cal) cal->setVerbosity(verbose);

  cal = createClass("tilealignment_");
  if (cal) cal->setVerbosity(verbose);
  cal = createClass("tiletimecalibration_");
  if (cal) cal->setVerbosity(verbose);
  cal = createClass("tilequality_");
  if (cal) cal->setVerbosity(verbose);
}


// ----------------------------------------------------------------------
Mu3eConditions::~Mu3eConditions() {
  cout << "Mu3eConditions::~Mu3eConditions()" << endl;
}


// ----------------------------------------------------------------------
calAbs* Mu3eConditions::createClass(string name) {

  // -- move forward
  if (name == "pixelqualitylm_") {
    name = "pixelqualitylmv2_";
    cout << "Mu3eConditions::createClass> INFO: pixelqualitylm_ is deprecated, using pixelqualitylmv2_ instead" << endl;
  }
  if (name == "eventstuffv2_") {
    name = "eventstuffv3_";
    cout << "Mu3eConditions::createClass> INFO: eventstuffv2_ is deprecated, using eventstuffv3_ instead" << endl;
  }
  if (name == "fibrequality_") {
    name = "fibrequalityv2_";
    cout << "Mu3eConditions::createClass> INFO: fibrequality_ is deprecated, using fibrequalityv2_ instead" << endl;
  }

  string tag("nada");
  for (auto it : fTags) {
    //cout << "Mu3eConditions::createClass> searching " << name << ", looking at " << it << endl;
    if (string::npos != it.find(name)) {
      tag = it;
      //cout << "Mu3eConditions::createClass> found " << tag << endl;
      break;
    }
  }

  // -- old GT: pixelqualitylm_XX is present, pixelqualitylmv2_ is not.
  //    The class name stays pixelqualitylmv2_ so the factory builds V2.
  //    The registration key stays the real tag, so the IOV hash stays valid.
  //    "pixelqualitylm_" does not match a v2 tag: the character after "lm" is "v".
  if ((string::npos != tag.find("nada")) && (name == "pixelqualitylmv2_")) {
    for (auto it : fTags) {
      if (string::npos != it.find("pixelqualitylm_")) {
        tag = it;
        cout << "Mu3eConditions::createClass> INFO: no pixelqualitylmv2_ in GT " << fGT
             << ", registering " << tag << " as calPixelQualityLMV2" << endl;
        break;
      }
    }
  }

  // -- old GT: fibrequality_XX is present, fibrequalityv2_ is not.
  //    The class name stays fibrequalityv2_ so the factory builds V2.
  //    The registration key stays the real tag, so the IOV hash stays valid.
  //    "fibrequality_" does not match a v2 tag: the character after "y" is "v".
  if ((string::npos != tag.find("nada")) && (name == "fibrequalityv2_")) {
    for (auto it : fTags) {
      if (string::npos != it.find("fibrequality_")) {
        tag = it;
        cout << "Mu3eConditions::createClass> INFO: no fibrequalityv2_ in GT " << fGT
             << ", registering " << tag << " as calFibreQualityV2" << endl;
        break;
      }
    }
  }

  // -- old GT: eventstuffv2_XX is present, eventstuffv3_ is not.
  //    "eventstuffv2_" does not match a v3 tag: the character after "v" is "2".
  if ((string::npos != tag.find("nada")) && (name == "eventstuffv3_")) {
    for (auto it : fTags) {
      if (string::npos != it.find("eventstuffv2_")) {
        tag = it;
        cout << "Mu3eConditions::createClass> INFO: no eventstuffv3_ in GT " << fGT
             << ", registering " << tag << " as calEventStuffV3" << endl;
        break;
      }
    }
  }

  if (string::npos != tag.find("nada")) {
    cout << "Mu3eConditions::createClass> ------- No tag " << name 
         << " in GT " << fGT << ", not creating " << name 
         << " (not a problem, a priori: life moves on, conscious decision, ...)"
         << endl;
    return 0;
  }

  return createClassWithDB(name, tag, fDB);
}


// ----------------------------------------------------------------------
calAbs* Mu3eConditions::createClass(string name, string tag) {
  return createClassWithDB(name, tag, fDB);
}


// ----------------------------------------------------------------------
calAbs* Mu3eConditions::createClassWithDB(string name, string tag, cdbAbs *db) {
  calAbs* a(0);
  //dbx  auto tbegin = std::chrono::high_resolution_clock::now();

  Mu3eCalFactory *mcf = Mu3eCalFactory::instance(fGT, db);
  mcf->setVerbosity(fVerbose);

  a = mcf->createClassWithDB(name, tag, db);

  //dbx  auto tend = std::chrono::high_resolution_clock::now();
  //dbx  if (fPrintTiming) cout << chrono::duration_cast<chrono::microseconds>(tend-tbegin).count()
  //dbx                         << "us ::timing::" << tag << " ctor"
  //dbx                         << endl;

  if (fPrintTiming) a->setPrintTiming(fPrintTiming);
  //dbx  tbegin = chrono::high_resolution_clock::now();
  a->setIOVs(getIOVs(tag));
  registerCalibration(tag, a);
  //dbx tend = chrono::high_resolution_clock::now();
  //dbx if (fPrintTiming) cout << chrono::duration_cast<chrono::microseconds>(tend-tbegin).count()
  //dbx << "us ::timing " << tag << " registerCalibration"
  //dbx << endl;
  return a;
}


// ----------------------------------------------------------------------
void Mu3eConditions::registerCalibration(string tag, calAbs *c) {
  cout << "Mu3eConditions::registerCalibration> name ->" << c->getName()
       << "<- with tag ->" << tag << "<-";
  if (fCalibrations.find(tag) == fCalibrations.end()) {
    // -- not found, do nothing
  } else {
    // -- found, delete it
    fCalibrations.erase(tag);
    cout << " already exists; replacing this calibration!!";
  }
  fCalibrations.insert(make_pair(tag, c));
  cout << " ...  done" << endl;
}


// ----------------------------------------------------------------------
void Mu3eConditions::setRunNumber(int runnumber) {
  if (fVerbose > 2)   cout << "Mu3eConditions::setRunNumber(" << runnumber << "), old runnumber = "
                           << fRunNumber
                           << " fCalibrations.size() = " << fCalibrations.size()
                           << endl;

  // -- safe guard to keep Mu3eConditions::setRunNumber free of DB checks in mu3e code
  if (!fDB) return;

  //dbx  auto tbegin = chrono::high_resolution_clock::now();
  //dbx auto tend = chrono::high_resolution_clock::now();

  if (runnumber != fRunNumber) {
    fRunNumber = runnumber;
    // -- call update for all registered calibrations
    //    each calibration will check with its tag/IOV whether an update is required
    for (auto it: fCalibrations) {
      if (0) cout << "Mu3eConditions::setRunNumber> call update runnumber = " << runnumber
                  << " tag = " << it.first
                  << endl;
      //dbx tbegin = chrono::high_resolution_clock::now();
      it.second->update(getHash(runnumber, it.first));
      //dbx tend = chrono::high_resolution_clock::now();
      //dbx if (fPrintTiming) cout << chrono::duration_cast<chrono::microseconds>(tend-tbegin).count()
      //dbx                        << "us ::timing::" << it.first << " update"
      //dbx                        << endl;
    }
  }
}


// ----------------------------------------------------------------------
vector<string> Mu3eConditions::getTags(string filter) {
  vector<string> result;
  for (auto it: fTags) {
    if (fVerbose > 10) {
      cout << "  Mu3eConditions::getTags(" << filter << ")> looking at " << it << endl;
    }
    if (filter != "unset") {
      if (string::npos != it.find(filter)) result.push_back(it);
    } else {
      result.push_back(it);
    }
  }
  return result;
}


// ----------------------------------------------------------------------
calAbs* Mu3eConditions::getCalibration(std::string name) {
  // -- pixelqualitylmv2_ falls back to a registered pixelqualitylm_XX key.
  //    eventstuffv3_ falls back to a registered eventstuffv2_XX key.
  //    fibrequalityv2_ falls back to a registered fibrequality_XX key.
  //    The new key wins when both are present.
  //    "fibrequality_" does not match a v2 tag: the character after "y" is "v".
  calAbs *legacy(0);
  for (auto it: fCalibrations) {
    if (fVerbose > 10) cout << "  Mu3eConditions::getCalibration> looking at " << it.first << endl;
    if (string::npos != it.first.find(name)) return it.second;
    if ((name == "pixelqualitylmv2_") && (string::npos != it.first.find("pixelqualitylm_"))) {
      legacy = it.second;
    }
    if ((name == "eventstuffv3_") && (string::npos != it.first.find("eventstuffv2_"))) {
      legacy = it.second;
    }
    if ((name == "fibrequalityv2_") && (string::npos != it.first.find("fibrequality_"))) {
      legacy = it.second;
    }
  }
  if (legacy) {
    if (name == "eventstuffv3_") {
      cout << "Mu3eConditions::getCalibration> INFO: eventstuffv3_ not registered, using eventstuffv2_" << endl;
    } else if (name == "fibrequalityv2_") {
      cout << "Mu3eConditions::getCalibration> INFO: fibrequalityv2_ not registered, using fibrequality_" << endl;
    } else {
      cout << "Mu3eConditions::getCalibration> INFO: pixelqualitylmv2_ not registered, using pixelqualitylm_" << endl;
    }
    return legacy;
  }
  return 0;
}


// ----------------------------------------------------------------------
bool Mu3eConditions::replaceCalibration(std::string name, std::string replacementTag) {
  if (!fDB) return false;

  std::string oldTag;
  calAbs* oldCal = 0;
  for (auto it : fCalibrations) {
    if (string::npos != it.first.find(name)) {
      oldTag = it.first;
      oldCal = it.second;
      break;
    }
  }
  if (!oldCal) {
    cout << "Mu3eConditions::replaceCalibration> no calibration matching " << name << endl;
    return false;
  }

  cout << "Mu3eConditions::replaceCalibration> replacing " << oldTag
       << " with " << replacementTag << endl;

  delete oldCal;
  fCalibrations.erase(oldTag);

  // -- update fTags: replace old with new
  for (auto& t : fTags) {
    if (t == oldTag) { t = replacementTag; break; }
  }

  // -- fetch IOVs for replacement tag
  auto m = fDB->readIOVs({replacementTag});
  fIOVs[replacementTag] = m[replacementTag];

  calAbs* a = createClassWithDB(name, replacementTag, fDB);
  if (a) {
    // -- load payload for current run (same as setRunNumber does for other calibrations)
    a->update(getHash(fRunNumber, replacementTag));
  }
  return (a != 0);
}



// ----------------------------------------------------------------------
bool Mu3eConditions::replaceCalibration(std::string replacementTag) {
  if (!fDB) return false;

  std::string oldTag;
  calAbs* oldCal = 0;
  std::string name = replacementTag.substr(0, replacementTag.find("_")+1);
  for (auto it : fCalibrations) {
    if (string::npos != it.first.find(name)) {
      oldTag = it.first;
      oldCal = it.second;
      break;
    }
  }
  if (!oldCal) {
    cout << "Mu3eConditions::replaceCalibration> no calibration matching " << name << " in " << replacementTag << endl;
    return false;
  }

  return replaceCalibration(name, replacementTag);
}


// ----------------------------------------------------------------------
void Mu3eConditions::printCalibrations() {
  for (auto it: fCalibrations) {
    cout << it.second->getName() << endl;
  }
}



// ----------------------------------------------------------------------
int Mu3eConditions::whichIOV(int runnumber, string tag) {
  int iov(-1);
  for (auto it : fIOVs[tag]) {
    if (it > runnumber) {
      break;
    } else {
      iov = it;
    }
  }
  return iov;
}


// ----------------------------------------------------------------------
string Mu3eConditions::getHash(int runnumber, string tag) {
  int iov = whichIOV(runnumber, tag);
  // cout << "getHash: runnumber = " << runnumber << " tag = " << tag << " iov = " << iov << endl;
  // -- hash is a misnomer here
  std::stringstream ssHash;
  ssHash << "tag_" << tag << "_iov_" << iov;
  if (fVerbose > 4) cout << "calAbs::getHash(" << runnumber << ", " << tag << ") = " << ssHash.str() << endl;
  return ssHash.str();
}


// ----------------------------------------------------------------------
runRecord Mu3eConditions::getRunRecord(int irun) {
  return fDB->getRunRecord(irun);
}


// ----------------------------------------------------------------------
vector<string> Mu3eConditions::getAllRunNumbers() {
  return fDB->getAllRunNumbers();
}


// ----------------------------------------------------------------------
void Mu3eConditions::registerConf(std::string cfgName, cfgPayload c) {
  string hash = "cfg_" + cfgName + "_" + fGT;
  cout << "Mu3eConditions::registerConf> cfgName ->" << cfgName
       << "<- with hash ->" << hash << "<-";
  if (fConfigs.find(hash) == fConfigs.end()) {
    // -- not found, do nothing
  } else {
    // -- found, delete it
    fConfigs.erase(hash);
    cout << " already exists; replacing this config!!";
  }
  fConfigs.insert(make_pair(hash, c));
  cout << " ...  done" << endl;
}


// ----------------------------------------------------------------------
string Mu3eConditions::getConfString(string cfgName) {
  string hash = "cfg_" + cfgName + "_" + fGT;
  if (fVerbose > 2) cout << "Mu3eConditions::getConfString(" << cfgName
                         << ") -> hash = " << hash
                         << endl;
  return getConfStringWithHash(hash);
}


// ----------------------------------------------------------------------
string Mu3eConditions::getConfStringWithHash(string hash) {
  if (fVerbose > 2) cout << "Mu3eConditions::getConfStringWithHash(" << hash << ") " << endl;

  if (fConfigs.find(hash) == fConfigs.end()) {
    if (fVerbose > 2) cout << "Mu3eConditions::getConfString(" << hash
                           << ") not cached, retrieve from DB"
                           << endl;
    cfgPayload cfg = fDB->getConfig(hash);
    fConfigs.insert(make_pair(hash, cfg));
  } else {
    if (fVerbose > 4) cout << "calAbs::getPayload(" << hash
                           << ") cached."
                           << endl;
  }

  map<string, cfgPayload>::iterator it = fConfigs.find(hash);
  return it->second.fCfgString;
}


// ----------------------------------------------------------------------
void Mu3eConditions::localCalPayloads(string scals) {
  Mu3eCalFactory *mcf = Mu3eCalFactory::instance(fGT, 0);

  vector<string> cals;
  split(scals, ':', cals);
  for (auto it: cals) {
    string dir  = it.substr(0, it.rfind("/"));
    string hash = it.substr(it.rfind("/")+1);
    cout << "dir ->" << dir << "<-,  hash ->"<< hash << "<-" << endl;

    calAbs *a = mcf->createClassFromFile(hash, dir);
    string tagName = hash.substr(0, hash.find("_"));
    registerCalibration(tagName, a);
  }

}


// ----------------------------------------------------------------------
void Mu3eConditions::localCfgPayloads(string scfgs) {
  vector<string> configs;
  split(scfgs, ':', configs);
  for (auto it: configs) {
    string dir  = it.substr(0, it.rfind("/"));
    string hash = it.substr(it.rfind("/")+1);
    cout << "Mu3eConditions::localCfgPayloads> dir ->" << dir << "<-,  hash ->"<< hash << "<-" << endl;

    cfgPayload cfg;
    cfg.readFromFile(hash, dir);
    if (cfg.fError == "Error: file not found") {
      cout << "file ->" << dir << "/" << hash << "<- not found" << endl;
      return;
    }
    string cname = hash;
    replaceAll(cname, "cfg_", "");
    cname = cname.substr(0, cname.find("_"));
    registerConf(cname, cfg);
  }

}
