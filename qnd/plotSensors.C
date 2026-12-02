#include <TH1.h>

#include "../db0/cdb2/calPixelAlignment.hh"

using namespace std;

// moor>rr
// Loading libs 1
// root [0] gSystem->Load("lib/libCDB.so");
// root [1] .L plotSensors.C
// root [2] plotSensorsInPayload()
// calPixelAlignment::printBLOB(string)
//    header: deadface
//    sensor = 1 v = 17.1623/18.9985/-41.4355 row = 0.0306147/-0.0739104/9.79717e-18 col = 8.27492e-18/-7.1768e-18/-0.08/n = 250/256 rest = 23.18/20.66/0.07/0.08
//    sensor = 2 v = 17.1623/18.9985/-20.7355 row = 0.0306147/-0.0739104/9.79717e-18 col = 8.27492e-18/-7.1768e-18/-0.08/n = 250/256 rest = 23.18/20.66/0.07/0.08
//    sensor = 3 v = 17.1623/18.9985/-0.0355183 row = 0.0306147/-0.0739104/9.79717e-18 col = 8.27492e-18/-7.1768e-18/-0.08/n = 250/256 rest = 23.18/20.66/0.07/0.08



void plotSensorsInPayload(string payload = "tag_pixelalignment_datav8.0=2026V0_iov_9411") {

  // -- read cabling map from payload
  calPixelAlignment cpa;
  cpa.readPayloadFromFile(payload,"/Users/ursl/data/mu3e/test-cdb/payloads/pixelalignment_datav8.0=2026V0/0009/");
  cpa.calculate(payload);
  cout << cpa.printBLOBString(cpa.makeBLOB()) << endl;

}

