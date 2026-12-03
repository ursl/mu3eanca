#include <Rtypes.h>
#include <TAttMarker.h>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <set>
#include <cmath>
#include <TFile.h>
#include <TTree.h>
#include <TF1.h>
#include <TCanvas.h>
#include <TLatex.h>
#include <TH1.h>
#include <TH2.h>
#include <TLine.h>
#include <string.h>
#include <unordered_map>
#include <sstream>

#include "cdbRest.hh"
#include "cdbJSON.hh"
#include "runRecord.hh"


#include "Mu3eConditions.hh"
#include "calPixelAlignment.hh"
#include "calCablingMap.hh"

#include "util.hh"

using namespace std;

// ----------------------------------------------------------------------
// anaPixelPixelAlignment 
// ----------------
//
// Visualize pixelalignment and cablingMap
//
// ----------------------------------------------------------------------


// ----------------------------------------------------------------------
int main(int argc, char *argv[]) {

  // -- command line arguments
  string filename("anaPixelAlignment.root");
  string gt("datav8.1=2026V0");
  string db("/Users/ursl/data/mu3e/test-cdb");
  int verbose(0);
  for (int i = 0; i < argc; i++) {
    if (!strcmp(argv[i], "-db"))    {db = argv[++i];}  
    if (!strcmp(argv[i], "-g"))     {gt = argv[++i];}
    if (!strcmp(argv[i], "-v"))     {verbose = 1;}
  }

  cdbAbs *pDB(0);
  if (string::npos != db.find("rest") || string::npos != db.find("http://")) {
    string ms("http://mu3edb0.psi.ch/cdb");
    pDB = new cdbRest(ms, verbose);
  } else {
    // -- hope for the best that this is a JSON directory
    cout << "Using JSON directory: " << db << endl;
    pDB = new cdbJSON(db, verbose);
  }

  // -- initialize the conditions
  Mu3eConditions *pDC = Mu3eConditions::instance(gt, pDB);
  pDC->setVerbosity(verbose);
  vector<string> vTags = pDC->getTags();
  // -- keep the definition of the run ranges from the CDB
  vector<int> vIoV;
  bool foundPQ(false);
  for (auto it: vTags) {
    if (string::npos != it.find("pixelqualitylm_")) {
      foundPQ = true;
      vIoV = pDC->getIOVs(it);
      cout << "Tag " << it << " has " << vIoV.size() << " IOVs: ";
      for (auto itIoV: vIoV)  cout << itIoV << " ";
      cout << endl;
    }
  }
  if (!foundPQ) {
    cout << "ERROR: no pixel quality data found" << endl;
    return 0;
  }


  // ---------------------------------------------------------------------------------------------------
  // -- Proper start of analysis of payloads
  // ---------------------------------------------------------------------------------------------------

  // -- get pixel alignment
  calPixelAlignment *pPA = (calPixelAlignment*)pDC->getCalibration("pixelalignment_");
  if (pPA) {
    cout << "pixelalignment_ found" << endl;
    pPA->setVerbosity(verbose);
  } else {
    cout << "pixelalignment_ not found" << endl;
    return 0;
  }
  // -- get cabling map
  calCablingMap *pCM = (calCablingMap*)pDC->getCalibration("cablingmap_");
  if (pCM) {
    cout << "cablingmap_ found" << endl;
    pCM->setVerbosity(verbose);
  } else {
    cout << "cablingmap_ not found" << endl;
    return 0;
  }


}


