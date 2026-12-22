#include <iostream>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <cstdio>
#include <string.h>

#include "calTileQuality.hh"
#include "calFibreQualityV2.hh"
#include "calPixelQualityLMV2.hh"

#include <nlohmann/json.hpp>
using json = nlohmann::ordered_json;

using namespace std;

// ----------------------------------------------------------------------
// mkQualityPayloadsWithDetectorStatusJSON
// ---------------------------------------
// Parse the detector_status_runXX.json file to extract
// - tile quality
// - fibre quality
// - pixel totGrade and toAGrade and merge with the CSV information derived in fillQualityPixels
//
// Examples:
// ---------
// ./bin/mkQualityPayloadsWithDetectorStatusJSON -s detector_status_runXX.json -c csv/pixelqualitylmv2-runXX.csv -p payloads -g datav9.0=2026V0
// ----------------------------------------------------------------------

// ----------------------------------------------------------------------
void createPayload(string hash, calAbs *cal, string dirname, string schema, string comment) {
  cout << "createPayload with hash = " << hash << " comment = " << comment << " schema = " << schema << endl;
  payload pl;
  pl.fHash = hash;
  pl.fComment = comment;
  pl.fSchema = schema;
  pl.fBLOB = cal->makeBLOB();
  cal->writePayloadToFile(hash, dirname, pl);
}

// ----------------------------------------------------------------------
int runFromStatusFilename(const string& filename) {
  string base = filename;
  size_t slash = base.find_last_of("/\\");
  if (slash != string::npos) base = base.substr(slash + 1);
  size_t pos = base.find("run");
  if (pos == string::npos) return -1;
  return stoi(base.substr(pos + 3));
}

// ----------------------------------------------------------------------
// Copy detector_status JSON to tmp-detector_status_runRUN.json and drop
// Detector.Tile entries with id 0..4095. The original -s file is unchanged.
string writeFilteredStatusFile(const string& statusfile, int runNumber) {
  ifstream INS(statusfile);
  if (!INS.is_open()) {
    cout << "mkQualityPayloadsWithDetectorStatusJSON> Error, cannot open " << statusfile << endl;
    return "";
  }
  json j;
  INS >> j;
  INS.close();

  if (!(j.contains("Detector") && j["Detector"].contains("Tile") && j["Detector"]["Tile"].is_array())) {
    cout << "mkQualityPayloadsWithDetectorStatusJSON> Error, no Detector.Tile array in " << statusfile << endl;
    return "";
  }

  json kept = json::array();
  int nRemoved(0);
  for (const auto& tile : j["Detector"]["Tile"]) {
    uint32_t id = tile.at("id").get<uint32_t>();
    if (id < 4096) {
      ++nRemoved;
      continue;
    }
    kept.push_back(tile);
  }
  j["Detector"]["Tile"] = kept;

  string tmpfile = string("tmp-detector_status_run") + to_string(runNumber) + ".json";
  ofstream OUT(tmpfile);
  if (!OUT.is_open()) {
    cout << "mkQualityPayloadsWithDetectorStatusJSON> Error, cannot write " << tmpfile << endl;
    return "";
  }
  OUT << j.dump() << endl;
  OUT.close();
  cout << "mkQualityPayloadsWithDetectorStatusJSON> wrote " << tmpfile
       << " after removing " << nRemoved << " tiles with id < 4096, kept "
       << kept.size() << endl;
  return tmpfile;
}

// ----------------------------------------------------------------------
int main(int argc, char *argv[]) {
  string statusfile(""), csvfile(""), payloaddir("./payloads"), gt("datav9.0=2026V0");
  string jsondir("");
  for (int i = 0; i < argc; i++) {
    if (!strcmp(argv[i], "-s")) {statusfile = argv[++i];}
    if (!strcmp(argv[i], "-c")) {csvfile = argv[++i];}
    if (!strcmp(argv[i], "-p")) {payloaddir = argv[++i];}
    if (!strcmp(argv[i], "-g")) {gt = argv[++i];}
    if (!strcmp(argv[i], "-j")) {jsondir = argv[++i];}
  }

  if (statusfile == "" || csvfile == "") {
    cout << "Usage: mkQualityPayloadsWithDetectorStatusJSON -s detector_status_runRUN.json -c csv/pixelqualitylmv2-runRUN.csv [-p payloads] [-g GT] [-j CDB]" << endl;
    return 0;
  }
  if (statusfile.find(".json") == string::npos) {
    cout << "mkQualityPayloadsWithDetectorStatusJSON> Error, -s needs a detector_status_runXX.json file" << endl;
    return 1;
  }

  int runNumber = runFromStatusFilename(statusfile);
  if (runNumber < 0) {
    cout << "mkQualityPayloadsWithDetectorStatusJSON> Error, cannot read run number from " << statusfile << endl;
    return 1;
  }
  cout << "run = " << runNumber << " gt = " << gt
       << " status = " << statusfile
       << " csv = " << csvfile
       << " payloads = " << payloaddir << endl;
  if (jsondir != "") {
    cout << "CDB = " << jsondir << endl;
  }

  string tmpstatus = writeFilteredStatusFile(statusfile, runNumber);
  if (tmpstatus == "") return 1;

  // -- tile quality from Detector.Tile
  calTileQuality *ctq = new calTileQuality();
  ctq->readJSON(tmpstatus);
  if (ctq->getPayloadSize() == 0) {
    cout << "mkQualityPayloadsWithDetectorStatusJSON> Error, no tile constants in " << tmpstatus << endl;
    delete ctq;
    remove(tmpstatus.c_str());
    return 1;
  }
  string tileHash = string("tag_tilequality_") + gt + string("_iov_") + to_string(runNumber);
  createPayload(tileHash, ctq, payloaddir, ctq->getSchema(), "tile quality from " + statusfile);
  delete ctq;

  // -- fibre quality from Detector.Fibre
  calFibreQualityV2 *cfq = new calFibreQualityV2();
  cfq->readJSON(tmpstatus);
  if (cfq->getPayloadSize() == 0) {
    cout << "mkQualityPayloadsWithDetectorStatusJSON> Error, no fibre constants in " << tmpstatus << endl;
    delete cfq;
    remove(tmpstatus.c_str());
    return 1;
  }
  string fibreHash = string("tag_fibrequalityv2_") + gt + string("_iov_") + to_string(runNumber);
  createPayload(fibreHash, cfq, payloaddir, cfq->getSchema(), "fibre quality V2 from " + statusfile);
  delete cfq;

  // -- pixel quality from fillQualityPixels CSV, then totGrade/toAGrade from Detector.Pixel
  calPixelQualityLMV2 *cpq = new calPixelQualityLMV2();
  cpq->readCsv(csvfile);
  if (cpq->getPayloadSize() == 0) {
    cout << "mkQualityPayloadsWithDetectorStatusJSON> Error, no pixel constants in " << csvfile << endl;
    delete cpq;
    remove(tmpstatus.c_str());
    return 1;
  }
  cpq->applyDetectorStatusJSON(tmpstatus);
  string pixelHash = string("tag_pixelqualitylmv2_") + gt + string("_iov_") + to_string(runNumber);
  string pixelComment = "pixel quality V2 from " + csvfile + " with totGrade/toAGrade from " + statusfile
                        + ". " + calPixelQualityLMV2::getStatusDocumentation();
  createPayload(pixelHash, cpq, payloaddir, cpq->getSchema(), pixelComment);
  delete cpq;

  remove(tmpstatus.c_str());
  cout << "mkQualityPayloadsWithDetectorStatusJSON> removed " << tmpstatus << endl;
  return 0;
}
