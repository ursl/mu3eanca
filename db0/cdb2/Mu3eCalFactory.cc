#include "Mu3eCalFactory.hh"

#include "calDetConfV1.hh"
#include "calDetSetupV1.hh"
#include "calCablingMap.hh"
#include "calEventStuffV1.hh"
#include "calEventStuffV3.hh"
#include "calFibreAlignment.hh"
#include "calFibreQuality.hh"
#include "calFibreQualityV2.hh"
#include "calMppcAlignment.hh"
#include "calPixelAlignment.hh"
#include "calPixelEfficiency.hh"
#include "calPixelMask.hh"
#include "calPixelQualityLM.hh"
#include "calPixelQualityLMV2.hh"
#include "calPixelTimeCalibration.hh"
#include "calTileAlignment.hh"
#include "calTileTimeCalibration.hh"
#include "calTileQuality.hh"
#include <algorithm>
#include <chrono>

using namespace std;

Mu3eCalFactory* Mu3eCalFactory::fInstance = 0;


// ----------------------------------------------------------------------
Mu3eCalFactory* Mu3eCalFactory::instance(std::string gt, cdbAbs *db) {
  if (0 == fInstance) {
    fInstance = new Mu3eCalFactory(gt, db);
  }
  return fInstance;
}


// ----------------------------------------------------------------------
Mu3eCalFactory::Mu3eCalFactory(std::string gt, cdbAbs *db) : fGT(gt), fDB(db) {
  fVerbose = 10;
  if (fDB) {
    fTags       = fDB->readTags(fGT);
  }
  
}


// ----------------------------------------------------------------------
Mu3eCalFactory::~Mu3eCalFactory() {
  cout << "Mu3eCalFactory::~Mu3eCalFactory()" << endl;
}


// ----------------------------------------------------------------------
calAbs* Mu3eCalFactory::createClass(string name) {
  string tag("nada");
  for (auto it : fTags) {
    if (fVerbose > 0) cout << "Mu3eCalFactory::createClass> searching " << name << ", looking at " << it << endl;
    if (string::npos != it.find(name)) {
      tag = it;
      if (fVerbose > 0) cout << "Mu3eCalFactory::createClass> found " << tag << endl;
      break;
    }
  }
  
  if (string::npos != tag.find("nada")) {
    if (fVerbose > 0) cout << "Mu3eCalFactory::createClass> ERROR did not find tag containing " << name << endl;
    return 0;
  }
  
  return createClassWithDB(name, tag, fDB);
}


// ----------------------------------------------------------------------
calAbs* Mu3eCalFactory::createClass(string name, string tag) {
  return createClassWithDB(name, tag, fDB);
}


// ----------------------------------------------------------------------
calAbs* Mu3eCalFactory::createClassWithDB(string name, string tag, cdbAbs *db) {
  calAbs* a(0);
  if (name.find("cablingmap_") != string::npos)  {
    a = new calCablingMap(db, tag);
  } else if (name.find("detconfv1_") != string::npos)  {
    cout << "ERROR: detconfv1_ is deprecated. Use detsetupv1_ instead" << endl;
    return 0;
    a = new calDetConfV1(db, tag);
  } else if (name.find("detsetupv1_") != string::npos)  {
    a = new calDetSetupV1(db, tag);
  } else if (name.find("eventstuffv1_") != string::npos)  {
    a = new calEventStuffV1(db, tag);
  } else if (name.find("eventstuffv2_") != string::npos)  {
    // -- NB: new class for old tag!
    a = new calEventStuffV3(db, tag);
  } else if (name.find("eventstuffv3_") != string::npos)  {
    a = new calEventStuffV3(db, tag);
  } else if (name.find("fibrealignment_") != string::npos) {
    a = new calFibreAlignment(db, tag);
  } else if (name.find("fibrequalityv2_") != string::npos)  {
    a = new calFibreQualityV2(db, tag);
  } else if (name.find("fibrequality_") != string::npos)  {
    // -- NB: new class for old tag!
    a = new calFibreQualityV2(db, tag);
  } else if (name.find("mppcalignment_") != string::npos)  {
    a = new calMppcAlignment(db, tag);
  } else if (name.find("pixelalignment_") != string::npos) {
    a = new calPixelAlignment(db, tag);
  } else if (name.find("pixelqualitylm_") != string::npos)  {
    // -- NB: new class for old tag!
    a = new calPixelQualityLMV2(db, tag);
  } else if (name.find("pixelqualitylmv2_") != string::npos)  {
    a = new calPixelQualityLMV2(db, tag);
  } else if (name.find("pixelefficiency_") != string::npos)  {
    a = new calPixelEfficiency(db, tag);
  } else if (name.find("pixelmask_") != string::npos)  {
    a = new calPixelMask(db, tag);
  } else if (name.find("pixeltimecalibration_") != string::npos)  {
    a = new calPixelTimeCalibration(db, tag);
  } else if (name.find("tilealignment_") != string::npos)  {
    a = new calTileAlignment(db, tag);
  } else if (name.find("tilequality_") != string::npos)  {
    a = new calTileQuality(db, tag);
  } else if (name.find("tiletimecalibration_") != string::npos)  {
    a = new calTileTimeCalibration(db, tag);
  } else {
    cout << "ERROR: " << name
         << " is an unknown class. Nothing registered in Mu3Conditions"
         << endl;
    return 0;
  }
  
  if (fVerbose > 0) cout << "Mu3eCalFactory::createClassWithDB("
                           << name << ", " << db->getName()
                           << ", " << tag << ")"
                           << ", " << db->getName() << ") " << (a? " success" : "failure")
                           << endl;
                           
  return a;
}


// ----------------------------------------------------------------------
calAbs* Mu3eCalFactory::createClassFromFile(string hash, string dir) {
  calAbs* a(0);
  if (hash.find("cablingmap_") != string::npos)  {
    a = new calCablingMap();
  } else if (hash.find("detconfv1_") != string::npos)  {
    cout << "ERROR: detconfv1 is deprecated. Use detsetupv1_ instead" << endl;
    return 0;
  } else if (hash.find("detsetupv1_") != string::npos)  {
    a = new calDetSetupV1();
  } else if (hash.find("eventstuffv1_") != string::npos)  {
    a = new calEventStuffV1();
  } else if (hash.find("eventstuffv2_") != string::npos)  {
    // -- NB: new class for old tag!
    a = new calEventStuffV3();
  } else if (hash.find("eventstuffv3_") != string::npos)  {
    a = new calEventStuffV3();
  } else if (hash.find("fibrealignment_") != string::npos) {
    a = new calFibreAlignment();
  } else if (hash.find("fibrequalityv2_") != string::npos)  {
    a = new calFibreQualityV2();
  } else if (hash.find("fibrequality_") != string::npos)  {
    // -- NB: new class for old tag!
    a = new calFibreQualityV2();
  } else if (hash.find("mppcalignment_") != string::npos)  {
    a = new calMppcAlignment();
  } else if (hash.find("pixelalignment_") != string::npos) {
    a = new calPixelAlignment();
  } else if (hash.find("pixelqualitylm_") != string::npos)  {
    // -- NB: new class for old tag!
    a = new calPixelQualityLMV2();
  } else if (hash.find("pixelqualitylmv2_") != string::npos)  {
    a = new calPixelQualityLMV2();
  } else if (hash.find("pixeltimecalibration_") != string::npos)  {
    a = new calPixelTimeCalibration();
  } else if (hash.find("pixelefficiency_") != string::npos)  {
    a = new calPixelEfficiency();
  } else if (hash.find("pixelmask_") != string::npos)  {
    a = new calPixelMask();
  } else if (hash.find("tilealignment_") != string::npos)  {
    a = new calTileAlignment();
  } else if (hash.find("tilequality_") != string::npos)  {
    a = new calTileQuality();
  } else if (hash.find("tiletimecalibration_") != string::npos)  {
    a = new calTileTimeCalibration();
  } else {
    cout << "ERROR: " << hash
         << " indicates an unknown class. Nothing known in Mu3CalFactory"
         << endl;
    return 0;
  }
  
  a->readPayloadFromFile(hash, dir);
  if (a->getError().compare(0, 6, "Error:") == 0) {
    cout << "Mu3eCalFactory::createClassFromFile> " << a->getError() << endl;
    return a;
  }
  a->calculate(hash);
  
  if (fVerbose > 0) cout << "Mu3eCalFactory::createClassFromFile("
                           << hash  << ", " 
                           << dir << ")"
                           << " name: " << a->getName() << ", "
                           << (a? " success" : "failure")
                           << endl;
                           
  return a;
}
