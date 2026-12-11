#include <iostream>
#include <fstream>
#include <cstdlib>
#include <vector>
#include <string.h>

#include "base64.hh"

#include "Mu3eConditions.hh"
#include "cdbUtil.hh"
//no #include "cdbMongo.hh"
#include "cdbJSON.hh"
#include "cdbRest.hh"
#include "runRecord.hh"

#include "calPixelAlignment.hh"
#include "calMppcAlignment.hh"
#include "calDetSetupV1.hh"
#include "calEventStuffV1.hh"
#include "calEventStuffV2.hh"
#include "calEventStuffV3.hh"

#include "calPixelQualityLM.hh"
#include "calPixelQualityLMV2.hh"
#include "calPixelTimeCalibration.hh"
#include "calPixelEfficiency.hh"

#include "calTileQuality.hh"
#include "calTileTimeCalibration.hh"

#include "calFibreQuality.hh"

#include "calPixelMask.hh"

#include "cdbPayloadWriter.hh"

using namespace std;

void aFewRuns();
void printStuff(cdbAbs *, string gt);
void printAll(cdbAbs *);

// ----------------------------------------------------------------------
// testCDB
// -------
//
// Examples:
// ---------
//
// The following runs within the PSI network
//
// _build/conddb/test/testCDB -v 1 -gt mcidealv5.0 -db rest
// _build/conddb/test/testCDB -v 1 -gt mcidealv5.1 -db http://mu3edb0.psi.ch/cdb
//
// _build/conddb/test/testCDB -v 1 -gt mcidealv5.0 -db ~/data/mu3e/json10
//
// ./bin/testCDB -gt datav6.3=2025V0 -db ~/data/mu3e/cdb -m 12
//
// The following dumps the entire CDB contents
// _build/conddb/test/testCDB -v 1 -gt mcidealv5.0 -m 1
//
// The following dumps a config file
// _build/conddb/test/testCDB -v 1 -gt mcidealv5.0 -m 2
//
// The following dumps a runRecord
// _build/conddb/test/testCDB -v 1 -gt mcidealv5.0 -m 3
//
// The following prints GT and tag comments
// ./bin/testCDB -db ~/data/mu3e/cdb -m 19
// ----------------------------------------------------------------------


// ----------------------------------------------------------------------
int main(int argc, char* argv[]) {
  
  // -- command line arguments
  int mode(0), run(4001), verbose(0);
  string db("/Users/ursl/data/mu3e/cdb"), gt("datav7.1=2026V2"), filename("nada");
  string scals, sconfigs, chipid("0");
  for (int i = 0; i < argc; i++) {
    if (!strcmp(argv[i], "-cal")) {scals = string(argv[++i]);}
    if (!strcmp(argv[i], "-chipid")) {chipid = string(argv[++i]);}
    if (!strcmp(argv[i], "-cfg")) {sconfigs = string(argv[++i]);}
    if (!strcmp(argv[i], "-db"))  {db = string(argv[++i]);}
    if (!strcmp(argv[i], "-f"))  {filename = string(argv[++i]);}
    if (!strcmp(argv[i], "-gt"))  {gt = string(argv[++i]);}
    if (!strcmp(argv[i], "-m"))   {mode = atoi(argv[++i]);}
    if (!strcmp(argv[i], "-r"))   {run = atoi(argv[++i]);}
    if (!strcmp(argv[i], "-v"))   {verbose = atoi(argv[++i]);}
  }
  
  cdbAbs *pDB(0);
  if (string::npos != db.find("json")) {
    pDB = new cdbJSON(db, verbose);
  } else if (string::npos != db.find("mongo")) {
    string ms("mongodb://mu3edb0.psi.ch:27017/?directConnection=true&serverSelectionTimeoutMS=2000&appName=mongosh+1.7.1");
    //no    pDB = new cdbMongo(ms, verbose);
    cout << "ERROR: " << db << " not available in this context." << endl;
    return 0;
  } else if (string::npos != db.find("rest") || string::npos != db.find("http://")) {
    //    string ms("https://eu-central-1.aws.data.mongodb-api.com/app/data-pauzo/endpoint/data/v1/action/");
    string ms("http://mu3edb0.psi.ch/cdb");
    pDB = new cdbRest(ms, verbose);
  } else {
    // -- hope for the best that this is a JSON directory without the magic word
    pDB = new cdbJSON(db, verbose);
  }
  
  
  Mu3eConditions *pDC = Mu3eConditions::instance(gt, pDB);
  pDC->setVerbosity(verbose);
  pDC->setRunNumber(run);
  
  if (0 == mode) {
    cout << "----------------------------------------------------------------------" << endl;
    
    calAbs *cal0 = pDC->createClass("pixelalignment_");
    if (verbose > 0) cal0->setVerbosity(verbose);
    
    cout << "set run number to " << pDC->getRunNumber() << endl;
    printStuff(pDB, gt);
    cout << "----------------------------------------------------------------------" << endl;
  } else if (1 == mode) {
    printAll(pDB);
  } else if (2 == mode) {
    cout << "Test configuration" << endl;
    Mu3eConditions *pDC = Mu3eConditions::instance();
    string sconfDet = pDC->getConfString("detector");
    cout << "detector configuration" << endl;
    cout << "----------------------------------------------------------------------" << endl;
    cout << sconfDet << endl;
    cout << "----------------------------------------------------------------------" << endl;
    string sconfTrirec = pDC->getConfString("trirec");
    cout << "trirec configuration" << endl;
    cout << "----------------------------------------------------------------------" << endl;
    cout << sconfTrirec << endl;
    cout << "----------------------------------------------------------------------" << endl;
  } else if (3 == mode) {
    cout << "Test run record" << endl;
    Mu3eConditions *pDC = Mu3eConditions::instance();
    runRecord rr = pDC->getRunRecord(run);
    cout << "runRecord:" << endl;
    cout << "----------------------------------------------------------------------" << endl;
    cout << rr.json() << endl;
    cout << "----------------------------------------------------------------------" << endl;
  } else if (4 == mode) {
    cout << "Test payloads from different origins" << endl;
    Mu3eConditions *pDC = Mu3eConditions::instance();
    calAbs *cal = pDC->getCalibration("pixelalignment_");
    calPixelAlignment* cpa = dynamic_cast<calPixelAlignment*>(cal);
    cout << "==> default calPixelAlignment: " << endl;
    cpa->printBLOB(cal->makeBLOB(), 4);
    
    // -- create special pixelalignment for test purposes
    cout << "==> now setup new calPixelAlignment: " << endl;
    calPixelAlignment *cpa2 = new calPixelAlignment();
    cpa2->setVerbosity(10);
    string filename = "../ascii/sensors-mcidealnew.csv";
    string result = cpa2->readCsv(filename);
    if (string::npos == result.find("Error")) {
      string spl = cpa2->makeBLOB();
      string hash = string("tag_pixelalignment_") + string("new") + string("_iov_1");
      payload pl;
      pl.fHash = hash;
      pl.fComment = " pixel new";
      pl.fBLOB = spl;
      if (verbose) cpa2->printBLOB(spl);
      cpa2->writePayloadToFile(hash, ".", pl);
    } else {
      cout << "cdbInitDB> Error, file " << filename << " not found" << endl;
      return 0;
    }
    // -- create special mppcalignment for test purposes
    cout << "==> now setup new calMppcAlignment: " << endl;
    calMppcAlignment *cma2 = new calMppcAlignment();
    cma2->setVerbosity(10);
    string filename2 = "../ascii/mppcs-mcidealnew.csv";
    string result2 = cma2->readCsv(filename2);
    if (string::npos == result2.find("Error")) {
      string spl = cma2->makeBLOB();
      string hash = string("tag_mppcalignment_") + string("new") + string("_iov_1");
      payload pl;
      pl.fHash = hash;
      pl.fComment = " MPPC new";
      pl.fBLOB = spl;
      if (verbose) cma2->printBLOB(spl);
      cma2->writePayloadToFile(hash, ".", pl);
    } else {
      cout << "cdbInitDB> Error, file " << filename2 << " not found" << endl;
      return 0;
    }
    // -- read from file and register it as a new one  with pDC
    calPixelAlignment *cpa3 = new calPixelAlignment();
    cpa3->setVerbosity(10);
    cpa3->readPayloadFromFile("tag_pixelalignment_new_iov_1", ".");
    cpa3->calculate("tag_pixelalignment_new_iov_1");
    pDC->registerCalibration("pixelalignment_new", cpa3);
    // -- read this special one from Mu3Conditions
    calAbs *calNew = pDC->getCalibration("pixelalignment_new");
    calPixelAlignment* cpaNew = dynamic_cast<calPixelAlignment*>(calNew);
    cout << " new calPixelAlignment: " << endl;
    cpaNew->printBLOB(calNew->makeBLOB(), 4);
    
    // -- register it as the OLD one with pDC
    pDC->registerCalibration("pixelalignment_mcidealv5.0", cpa3);
    calAbs *calNewAsOld = pDC->getCalibration("pixelalignment_");
    calPixelAlignment* cpaNewAsOld = dynamic_cast<calPixelAlignment*>(calNewAsOld);
    cout << " newAsOld calPixelAlignment: " << endl;
    cpaNewAsOld->printBLOB(cpaNewAsOld->makeBLOB(), 4);
  } else if (5 == mode) {
    cout << "Test calibration payloads from different origins with command line options passed into vector" << endl;
    Mu3eConditions *pDC = Mu3eConditions::instance();
    pDC->localCalPayloads(scals);
    // -- printout
    calPixelAlignment* cpa = dynamic_cast<calPixelAlignment*>(pDC->getCalibration("pixelalignment_"));
    cpa->printBLOB(cpa->makeBLOB(), 4);
    calMppcAlignment* cma = dynamic_cast<calMppcAlignment*>(pDC->getCalibration("mppcalignment_"));
    cma->printBLOB(cma->makeBLOB(), 4);
    
  } else if (6 == mode) {
    cout << "Test config payloads from different origins with command line options passed into vector" << endl;
    Mu3eConditions *pDC = Mu3eConditions::instance();
    pDC->localCfgPayloads(sconfigs);
    cout << "conf trirec: " << endl;
    cout << pDC->getConfString("trirec") << endl;
    cout << pDC->getConfString("vertex") << endl;
    
  } else if (7 == mode) {
    string jsonFileName = string(LOCALDIR) + string("/ascii/detector.json");
    cout << "Test reading from " << jsonFileName << endl;
    calDetSetupV1 *cdc = new calDetSetupV1();
    cdc->setVerbosity(10);
    cdc->readJSON(jsonFileName);
    string sbla = cdc->makeBLOB();
    cdc->printBLOB(sbla, 1000);
    
  } else if (8 == mode) {
    cout << "Test run numbers" << endl;
    vector<string> vruns = pDB->getAllRunNumbers();
    for (auto it: vruns) {
      cout << "run number: " << it << endl;
    }
    
  } else if (9 == mode) {
    cout << "Test run numbers" << endl;
    vector<string> vruns = pDC->getAllRunNumbers();
    for (auto it: vruns) {
      cout << "run number: " << it << endl;
    }
  } else if (10 == mode) {
    cout << "Test pixel quality LM" << endl;
    calPixelQualityLM *cpq = new calPixelQualityLM();
    cpq->readCsv("/Users/ursl/mu3e/mu3eanca/run2025/analysis/csv/pixelqualitylm-run483.csv");
  } else if (11 == mode) {
    cout << "Test pixel time calibration" << endl;
    calPixelTimeCalibration *cpt = new calPixelTimeCalibration();
    cpt->readTxtFile("ascii/largecalib.calib");
    cpt->writeTxtFile("ascii/newlargecalib.calib");
    string sblob = cpt->makeBLOB();
    
    cpt->printBLOB(sblob, 1000);
    
    payload pl;
    pl.fHash = "tag_pixeltimecalibration_datav6.3=2025V0_iov_1";
    pl.fComment = "PixelTimeCalibration";
    pl.fSchema = cpt->getSchema();
    pl.fBLOB = sblob;
    cout << "######################################################################" << endl;
    cout << "### createPayload" << endl;
    cout <<  pl.printString(false) << endl;
    cpt->printBLOB(sblob);
    cout << "######################################################################" << endl;
    cpt->writeTxtFile("ascii/newlargecalibFromBLOB.calib");
    cpt->writePayloadToFile(pl.fHash, ".", pl);
    
    calPixelTimeCalibration *cpt2 = new calPixelTimeCalibration();
    cpt2->readPayloadFromFile("tag_pixeltimecalibration_iov_1", ".");
    cpt2->calculate("tag_pixeltimecalibration_iov_1");
    cpt2->writeTxtFile("ascii/newlargecalibFromPayload.calib");
  } else if (12 == mode) {
    cout << "Test tile quality" << endl;
    calTileQuality *ctq = new calTileQuality();
    ctq->readJSON("ascii/run3265_quality_overview.json");
    ctq->writeJSON("out-run3265_quality_overview.json");
    string sblob = ctq->makeBLOB();
    
    payload pl;
    pl.fHash = "tag_tilequality_datav6.3=2025V0_iov_1";
    pl.fComment = "TileQuality";
    pl.fSchema = ctq->getSchema();
    pl.fBLOB = sblob;
    cout << "######################################################################" << endl;
    cout << "### createPayload" << endl;
    cout <<  pl.printString(false) << endl;
    ctq->printBLOB(sblob, 1);
    cout << "######################################################################" << endl;
    ctq->writePayloadToFile(pl.fHash, ".", pl);
    
    calTileQuality *ctq2 = new calTileQuality();
    ctq2->readPayloadFromFile("tag_tilequality_datav6.3=2025V0_iov_1", ".");
    ctq2->calculate("tag_tilequality_datav6.3=2025V0_iov_1");
    ctq2->writeJSON("out-run3265_quality_overview_fromPayload.json");
    
  } else if (13 == mode) {
    cout << "Test fibre quality" << endl;
    calFibreQuality *cfq = new calFibreQuality();
    cfq->readCSV("ascii/fibres-asic-lockAndData-1.csv");
    cfq->writeCSV("out-fibres-asic-lockAndData-1.csv");
    string sblob = cfq->makeBLOB();
    cfq->printBLOB(sblob, 1000);
    payload pl;
    pl.fHash = "tag_fibrequality_datav6.3=2025V0_iov_1";
    pl.fComment = "FibreQuality";
    pl.fSchema = cfq->getSchema();
    pl.fBLOB = sblob;
    cout << "######################################################################" << endl;
    cout << "### createPayload" << endl;
    cout <<  pl.printString(false) << endl;
    cfq->printBLOB(sblob, 1);
    cout << "######################################################################" << endl;
    cfq->writePayloadToFile(pl.fHash, ".", pl);
    
    calFibreQuality *cfq2 = new calFibreQuality();
    cfq2->readPayloadFromFile("tag_fibrequality_datav6.3=2025V0_iov_1", ".");
    cfq2->calculate("tag_fibrequality_datav6.3=2025V0_iov_1");
    cfq2->writeCSV("out-fibres-asic-lockAndData-1_fromPayload.csv");
  } else if (14 == mode) {
    cout << "Test pixel efficiency" << endl;
    calPixelEfficiency *cpe = new calPixelEfficiency();
    cpe->readCsv("ascii/pixelefficiency-pattern.csv");
    cpe->writeCsv("out-pixelefficiency-pattern.csv");
    string sblob = cpe->makeBLOB();
    cpe->printBLOB(sblob, 1000);
    payload pl;
    pl.fHash = "tag_pixelefficiency_datav6.3=2025V0_iov_1";
    pl.fComment = "PixelEfficiency";
    pl.fSchema = cpe->getSchema();
    pl.fBLOB = sblob;
    cout << "######################################################################" << endl;
    cout << "### createPayload" << endl;
    cout <<  pl.printString(false) << endl;
    cpe->printBLOB(sblob, 1);
    cout << "######################################################################" << endl;
    cpe->writePayloadToFile(pl.fHash, ".", pl);
    
    calPixelEfficiency *cpe2 = new calPixelEfficiency();
    cpe2->readPayloadFromFile("tag_pixelefficiency_datav6.3=2025V0_iov_1", ".");
    cpe2->calculate("tag_pixelefficiency_datav6.3=2025V0_iov_1");
    cpe2->writeCsv("out-pixelefficiency-ideal_fromPayload.csv");
  } else if (15 == mode) {
    cout << "Test pixel quality LM" << endl;
    calPixelQualityLM *cpq = new calPixelQualityLM();
    cpq->readPayloadFromFile("tag_pixelqualitylm_datav6.3=2025V0_iov_5736", "/Users/ursl/data/mu3e/cdb/payloads");
    cpq->calculate("tag_pixelqualitylm_datav6.3=2025V0_iov_5736");
    int chip = 161;
    for (int col = 0; col < 15; col++) {
      for (int row = 0; row < 250; row += 50) {
        calPixelQualityLM::Status status = cpq->getStatus(chip, col, row);
        cout << "col/row: " << col << "/" << row << " status: " << status << ", ";
      }
      cout << endl;
    }
    for (int col = 100; col < 115; col++) {
      for (int row = 0; row < 250; row += 50) {
        calPixelQualityLM::Status status = cpq->getStatus(chip, col, row);
        cout << "col/row: " << col << "/" << row << " status: " << status << ", ";
      }
      cout << endl;
    }
    
    for (int col = 200; col < 215; col++) {
      for (int row = 0; row < 250; row += 50) {
        calPixelQualityLM::Status status = cpq->getStatus(chip, col, row);
        cout << "col/row: " << col << "/" << row << " status: " << status << ", ";
      }
      cout << endl;
    }
  } else if (16 == mode) {
    cout << "Test event stuff" << endl;
    calEventStuffV1 *ces = new calEventStuffV1();
    ces->readJSON("ascii/eventstuff-ideal.json");
    string sblob = ces->makeBLOB();
    ces->printBLOB(sblob, 1000);
    payload pl;
    pl.fHash = "tag_eventstuffv1_datav6.3=2025V0_iov_1";
    pl.fComment = "everything works fine";
    pl.fSchema = ces->getSchema();
    pl.fBLOB = sblob;
    cout << "######################################################################" << endl;
    cout << "### createPayload" << endl;
    cout <<  pl.printString(false) << endl;
    ces->printBLOB(sblob, 1);
    cout << "######################################################################" << endl;
    ces->writePayloadToFile(pl.fHash, ".", pl);
    
    calEventStuffV1 *ces2 = new calEventStuffV1();
    ces2->readPayloadFromFile("tag_eventstuffv1_datav6.3=2025V0_iov_1", ".");
    ces2->calculate("tag_eventstuffv1_datav6.3=2025V0_iov_1");
    ces2->printBLOB(ces2->makeBLOB(), 1000);
    payload pl2;
    pl2.fHash = "tag_eventstuffv1_datav6.3=2025V0_iov_1";
    pl2.fComment = "everything works fine";
    pl2.fSchema = ces2->getSchema();
    pl2.fBLOB = ces2->makeBLOB();
    cout << "######################################################################" << endl;
    cout << "### createPayload" << endl;
    cout <<  pl2.printString(false) << endl;
    ces2->printBLOB(ces2->makeBLOB(), 1);
    cout << "######################################################################" << endl;
    ces2->writePayloadToFile(pl2.fHash, ".", pl2);
  } else if (17 == mode) {
    cout << "Test replace calibration" << endl;
    Mu3eConditions *pDC = Mu3eConditions::instance();
    calPixelAlignment *cpa = dynamic_cast<calPixelAlignment*>(pDC->getCalibration("pixelalignment_"));
    cpa->printBLOB(cpa->makeBLOB(), 10); 
    bool result = pDC->replaceCalibration("pixelalignment_", "pixelalignment_datav6.3=2025V2test");
    if (result) {
      cout << "==> Replacement successful" << endl;
      calPixelAlignment *cpa2 = dynamic_cast<calPixelAlignment*>(pDC->getCalibration("pixelalignment_"));
      cpa2->printBLOB(cpa2->makeBLOB(), 12);
    } else {
      cout << "==> Replacement failed" << endl;
    }
  } else if (18 == mode) {
    cout << "Test replace calibration by replacement tag" << endl;
    Mu3eConditions *pDC = Mu3eConditions::instance();
    bool result = pDC->replaceCalibration("pixelalignment_datav6.3=2025V2test");
    if (result) {
      cout << "==> Replacement successful" << endl;
    } else {
      cout << "==> Replacement failed" << endl;
    }
    pDC->printCalibrations();
  } else if (19 == mode) {
    cout << "Test GT and tag comments" << endl;
    vector<string> vgt = pDB->readGlobalTags();
    for (auto igt : vgt) {
      if (gt != "unset" && igt != gt) continue;
      string comment = pDB->getGlobalTagComment(igt);
      cout << "GT " << igt << (comment.empty() ? "" : ": " + comment) << endl;

      vector<string> tags = pDB->readTags(igt);
      for (auto itt : tags) {
        string tagComment = pDB->getTagComment(itt);
        cout << "  tag " << itt  << (tagComment.empty() ? "" : ": " + tagComment) << endl;
      }
    }
  } else if (20 == mode) {
    cout << "Test pixel mask (reading binary mask files and creating a payload)" << endl;
    calPixelMask *cpm = new calPixelMask();
    cpm->readAllMaskBinaryFiles("/Users/ursl/data/mu3e/masks/tdac_files_bu_06_21_bestsofar/");
    //cpm->readMaskBinaryFile(scals);
    int chipid(-1);
    size_t pos = scals.find("mask_chip_");
    if (pos != std::string::npos) {
      std::sscanf(scals.c_str() + pos, "mask_chip_%d.bin", &chipid);
    }
    // cout << "chipid: " << chipid << endl;
    // if (chipid < 0) {
    //   cout << "Error: chipid not found" << endl;
    //   return 0;
    // }
    if (0) {
      for (int col = 0; col < 256; col++) {
        for (int row = 0; row < 250; row++) {
          enum Masked masked = cpm->getMasked(chipid, col, row);
          cout << "col: " << col << " row: " << row << " masked: " << masked << endl;
        }
      }
    }
    
    string sblob = cpm->makeBLOB();
    cpm->printBLOB(sblob, 1000);
    payload pl;
    pl.fHash = "tag_pixelmask_datav6.5=2025V0_iov_1";
    pl.fComment = "Tune 2, tdac_files_bu_06_21_bestsofar";
    pl.fSchema = cpm->getSchema();
    pl.fBLOB = sblob;
    cout << "######################################################################" << endl;
    cout << "### createPayload" << endl;
    cout <<  pl.printString(false) << endl;
    cpm->printBLOB(sblob, 1);
    cout << "######################################################################" << endl;
    cpm->writePayloadToFile(pl.fHash, ".", pl);    
  } else if (21 == mode) {
    cout << "Test pixel mask application " << endl;
    calPixelQualityLM *cpq = dynamic_cast<calPixelQualityLM*>(pDC->getCalibration("pixelqualitylm_"));
    int ichipid = ::stoi(chipid);
    cout << "chipid: " << ichipid << endl;
    for (int col = 0; col < 256; col++) {
      for (int row = 0; row < 250; row++) {
        calPixelQualityLM::Status status = cpq->getStatus(ichipid, col, row);
        cout << "chipid: " << chipid << " col: " << col << " row: " << row 
        << " status: " << status << " " << calPixelQualityLM::statusToString(status) << endl;
      }
    }
    
    cpq->resetIterator();
    uint32_t uchipid;
    while (cpq->getNextID(uchipid)) {
      cout << "chipid: " << uchipid << " has " << cpq->getNpixWithStatus(uchipid, calPixelQualityLM::Masked) << " masked pixels" << endl;
    }
  } else if (22 == mode) {
    cout << "Test pixel qualityLM/mask IOV chang " << endl;
    calPixelQualityLM *cpq = dynamic_cast<calPixelQualityLM*>(pDC->getCalibration("pixelqualitylm_"));
    calPixelMask *cpm = dynamic_cast<calPixelMask*>(pDC->getCalibration("pixelmask_"));
    vector<int> vruns = {4541, 5103, 5992};
    int ichipid = ::stoi(chipid);
    cout << "chipid: " << ichipid << endl;
    for (auto it : vruns) {
      pDC->setRunNumber(it);
      cout << "run: " << it << " " << cpq->getHash() << " / " << cpm->getHash() << endl;
      cout << ichipid << "/0/0: " << cpq->getStatus(ichipid, 0, 0) << " "
           << ichipid << "/10/11: " << cpq->getStatus(ichipid, 10, 11) << " "
           << 1318 << "/11/249: " << cpq->getStatus(1318, 11, 249) << " "
           << 1318 << "/89/249: " << cpq->getStatus(1318, 89, 249) << " "
           << 1318 << "/72/249: " << cpq->getStatus(1318, 72, 249) 
           << endl;
  
    } 
  } else if (23 == mode) {
      cout << "Test event stuff V2" << endl;
      calEventStuffV2 *ces = new calEventStuffV2();
      ces->readJSON("/Users/ursl/data/mu3e/run2025/raw/run04756.mid.lz4.json");
      string sblob = ces->makeBLOB();
      ces->printBLOB(sblob, 1000);
      payload pl;
      pl.fHash = "tag_eventstuffv2_datav6.9=2025V0_iov_4756";
      pl.fComment = "test run 4756";
      pl.fSchema = ces->getSchema();
      pl.fBLOB = sblob;
      cout << "######################################################################" << endl;
      cout << "### createPayload" << endl;
      cout <<  pl.printString(false) << endl;
      ces->printBLOB(sblob, 1);
      cout << "is valid? for run 4756 ->" << ces->isValid(4756) << "<- and for run 4757 ->" << ces->isValid(4757) << "<-"  
           << endl;
      cout << "######################################################################" << endl;
      ces->writePayloadToFile(pl.fHash, ".", pl);
  } else if (24 == mode) {
    cout << "Test tile time calibration" << endl;
    calTileTimeCalibration *ctt = new calTileTimeCalibration();
    ctt->readJSON("/Users/ursl/Downloads/calibration_run03274_config.json");

    cout << "corr for ID=7001, E= 90.7: " << ctt->getTimeWalkCorrectionNS(7001, 90.7) << endl;
    cout << "corr for ID=7001, E= 90.9: " << ctt->getTimeWalkCorrectionNS(7001, 90.9) << endl;
    cout << "corr for ID=7001, E= 98.9: " << ctt->getTimeWalkCorrectionNS(7001, 98.9) << endl;
    cout << "corr for ID=7001, E=459.0: " << ctt->getTimeWalkCorrectionNS(7001, 459.0) << endl;

    return 0;

    ctt->writeJSON("bla.json");



    string sblob = ctt->makeBLOB();
    ctt->printBLOB(sblob, 1000);
    cout << "######################################################################" << endl;
    cout << "### createPayload" << endl;
    ctt->printBLOB(sblob, 1);
    cout << "######################################################################" << endl;
    payload pl;
    pl.fHash = "tag_tiletimecalibration_datav6.9=2025V0_iov_3274";
    pl.fComment = "TileTimeCalibration";
    pl.fSchema = ctt->getSchema();
    pl.fBLOB = sblob;
    ctt->writePayloadToFile(pl.fHash, ".", pl);
    //    string sblob = ctt->makeBLOB();
    //  ctt->printBLOB(sblob, 1000);
  } else if (25 == mode) {
    // moor>./bin/testCDB -m 25 -gt datav6.9=2025V0 -r 4756
    // moor>./bin/testCDB -m 25 -gt datav6.9=2025V0 -r 4757
    cout << "Test event stuff V2" << endl;
    calEventStuffV2* ces = dynamic_cast<calEventStuffV2*>(pDC->getCalibration("eventstuffv2_"));
    cout << "is valid? for run 4756 ->" << ces->isValid(4756) << "<- and for run 4757 ->" << ces->isValid(4757) << "<-"  
         << endl;
    cout << "IOV run ->" << ces->getIovRun() << "<-" << endl;
  } else if (26 == mode) {
    cout << "Test string contents in BLOB" << endl;
    string s = "Hello, World!";
    vector<char> v;
    auto appendA = [&v](const array<char,8>& a) {
      v.insert(v.end(), a.begin(), a.end());
    };
    auto appendV = [&v](const vector<char>& a) {
      v.insert(v.end(), a.begin(), a.end());
    };
    appendA(uint2Blob(0xdeadface));
    appendV(string2Blob(s));
    const int nums[] = {7, 42, -3};
    for (int n : nums) appendA(int2Blob(n));
    appendV(string2Blob("done"));

    cout << "string: " << s << endl;
    string raw(v.begin(), v.end());
    string filename = "stringblob.b64";
    ofstream out(filename);
    out << base64_encode(raw) << endl;
    out.close();

    ifstream in(filename);
    string b64;
    getline(in, b64);
    in.close();
    cout << "reading from file" << endl;
    string decoded = base64_decode(b64);
    vector<char> back(decoded.begin(), decoded.end());
    vector<char>::iterator it = back.begin();
    unsigned int header = blob2UnsignedInt(getData(it));
    string text = getStringData(it);
    int n0 = blob2Int(getData(it));
    int n1 = blob2Int(getData(it));
    int n2 = blob2Int(getData(it));
    string tail = getStringData(it);
    cout << "header: 0x" << hex << header << dec << endl;
    cout << "blob2string: " << text << endl;
    cout << "numbers: " << n0 << " " << n1 << " " << n2 << endl;
    cout << "tail: " << tail << endl;
  } else if (27 == mode) {
    cout << "Test event stuff V3" << endl;
    calEventStuffV3 *ces = new calEventStuffV3();
    if (filename != "nada") {
      ces->readJSON(filename);
    } else {
      ces->readJSON("/Users/ursl/data/mu3e/run2026/raw/012/run12609.mid.lz4.json");
    }
    string sblob = ces->makeBLOB();
    ces->printBLOB(sblob, 1000);
    payload pl;
    pl.fHash = "tag_eventstuffv3_datav7.1=2026V0_iov_" + to_string(run);
    pl.fComment = "test run " + to_string(run);
    pl.fSchema = ces->getSchema();
    pl.fBLOB = sblob;
    cout << "######################################################################" << endl;
    cout << "### createPayload" << endl;
    cout <<  pl.printString(false) << endl;
    ces->printBLOB(sblob, 1);
    cout << "######################################################################" << endl;
    ces->writePayloadToFile(pl.fHash, ".", pl);
    cout << "Payload written to " << pl.fHash << endl;
    cout << "and now readback" << endl;
    ces->readPayloadFromFile(pl.fHash, ".");
    ces->calculate(pl.fHash);
    ces->printBLOB(ces->makeBLOB(), 1000);
  } 
  else if (28 == mode) {
    cout << "Test pixel quality LMV2" << endl;
    cdbPayloadWriter writer;
    writer.writePixelQualityLMV2IdealInput("out-pixelqualitylmv2-ideal.csv", "ideal");
    cout << "Pixel quality LMV2 ideal input written to out-pixelqualitylmv2-ideal.csv" << endl;

    calPixelQualityLMV2 *cpq = new calPixelQualityLMV2();
    cpq->readCsv("out-pixelqualitylmv2-ideal.csv");
    //cpq->calculate("out-pixelqualitylmv2-ideal.csv");
    cpq->printBLOB(cpq->makeBLOB(), 1000);
    cout << "Payload written to CSV " << "out2-pixelqualitylmv2-ideal.csv" << endl;
    cpq->writeCsv("out2-pixelqualitylmv2-ideal.csv");

    // -- payload writing and re-rereading
    string sblob = cpq->makeBLOB();
    cpq->printBLOB(sblob, 1000);
    payload pl;
    pl.fHash = "tag_pixelqualitylmv2_datav8.XV0_iov_1";
    pl.fComment = "pixel quality LMV2 ideal from CSV";
    pl.fSchema = cpq->getSchema();
    pl.fBLOB = sblob;
    cout << "######################################################################" << endl;
    cout << "### createPayload" << endl;
    cout <<  pl.printString(false) << endl;
    cpq->printBLOB(sblob, 1);
    cout << "######################################################################" << endl;
    cpq->writePayloadToFile(pl.fHash, ".", pl);
    cout << "Payload written to " << pl.fHash << endl;
    cout << "and now readback" << endl;

    calPixelQualityLMV2 *cpq2 = new calPixelQualityLMV2();
    cpq2->readPayloadFromFile(pl.fHash, ".");
    payload pl2;
    pl2.fHash = "tag_pixelqualitylmv2_datav8.XV0_iov_2";
    pl2.fComment = "pixel quality LMV2 ideal from CSV, second payload";
    pl2.fSchema = cpq2->getSchema();
    pl2.fBLOB = sblob;
    cpq2->writePayloadToFile(pl2.fHash, ".", pl2);
    cout << "Payload written to " << pl2.fHash << endl;
    cout << "######################################################################" << endl;
  } else if (29 == mode) {
    // One Mu3eConditions, chosen with -gt. The lookup is always pixelqualitylmv2_.
    // An old GT is reached through the pixelqualitylm_XX registration.
    // moor> ./bin/testCDB -m 29 -gt datav6.3=2025V0 -r 5736 -chipid 1101
    // moor> ./bin/testCDB -m 29 -gt datav7.1=2026V2 -r 4001 -chipid 1101
    cout << "Test pixelqualitylmv2 via Mu3eConditions, GT " << gt
         << " run " << pDC->getRunNumber() << endl;
    calAbs *cal = pDC->getCalibration("pixelqualitylmv2_");
    calPixelQualityLMV2 *cpq = dynamic_cast<calPixelQualityLMV2*>(cal);
    if (!cpq) {
      cout << "getCalibration(pixelqualitylmv2_) returned no calPixelQualityLMV2" << endl;
      return 0;
    }
    string registered("unset");
    for (auto it : pDC->getCalibrations()) {
      if (it.second == cal) {
        registered = it.first;
        break;
      }
    }
    cout << "registered tag: " << registered << endl;
    cout << "class name: " << cpq->getName() << endl;
    cout << "hash: " << cpq->getHash() << endl;
    cout << "IOV run: " << cpq->getIovRun() << endl;
    cout << "chips: " << cpq->getPayloadSize() << endl;

    auto show = [&](unsigned int id) {
      cout << "chip " << id
           << " link A/B/C/M "
           << cpq->getLinkStatus(id, 0) << "/"
           << cpq->getLinkStatus(id, 1) << "/"
           << cpq->getLinkStatus(id, 2) << "/"
           << cpq->getLinkStatus(id, 3)
           << " ckdivend " << cpq->getCkdivend(id)
           << " " << cpq->getCkdivend2(id)
           << " overflow " << cpq->getLVDSOverflowRate(id)
           << " lvds " << cpq->getLVDSErrorRate(id, 0)
           << "/" << cpq->getLVDSErrorRate(id, 1)
           << "/" << cpq->getLVDSErrorRate(id, 2)
           << "/" << cpq->getLVDSErrorRate(id, 3)
           << " Good " << cpq->getNpixWithStatus(id, calPixelQualityLMV2::Good)
           << " Noisy " << cpq->getNpixWithStatus(id, calPixelQualityLMV2::Noisy)
           << endl;
    };

    int ichipid = ::stoi(chipid);
    if (ichipid > 0) show(static_cast<unsigned int>(ichipid));

    cpq->resetIterator();
    uint32_t id(0);
    int nprint(0);
    while (cpq->getNextID(id) && nprint < 5) {
      if (static_cast<int>(id) == ichipid) continue;
      show(id);
      ++nprint;
    }
  }
  return 0;
}


// ----------------------------------------------------------------------
void printStuff(cdbAbs *db, string gt) {
  Mu3eConditions *pDC = Mu3eConditions::instance();
  vector<string> vgt = pDC->getGlobalTags();
  for (auto igt : vgt) {
    cout << "GT " << igt << endl;
    vector<string> tags = pDC->getTags();
    for (auto itt : tags) {
      cout << " tag: " << itt << endl;
      vector<int> iovs = pDC->getIOVs(itt);
      for (auto ittt :  iovs) {
        cout << "   iov " << ittt << endl;
      }
    }
  }
  
  payload pl = db->getPayload("tag_pixelalignment_" + gt + "_iov_1");
  cout << "printStuff> pixel payload: " << pl.printString(false) << endl;
  
  runRecord rr = db->getRunRecord(4001);
  rr.print();
}


// ----------------------------------------------------------------------
void aFewRuns() {
  Mu3eConditions *pDC = Mu3eConditions::instance();
  cout << "DB " << pDC->getGlobalTag() << endl;
  vector<int> vruns{23,24,157,201,202};
  pDC->printCalibrations();
  
  calPixelAlignment *cl = dynamic_cast<calPixelAlignment*>(pDC->getCalibration("pixelalignment_"));
  std::cout << "cl = " << cl << std::endl;
  
  //  calPixelAlignment *al = dynamic_cast<calPixelAlignment*>(cal);
  for (auto it: vruns) {
    pDC->setRunNumber(it);
    cout << "now for run = " << it << " payload hash ->" << cl->getHash() << "<-" << endl;
    // -- not any more. calAbs* classes are filled from BLOBs, not directly (except though makeBLOB)
    // double vx;
    // al->setVxAddr(&vx);
    // al->fillVars(1);
    // cout << "vx[1]  = " << vx << endl;
    // al->fillVars(33);
    // cout << "vx[33] = " << vx << endl;
  }
}


// ----------------------------------------------------------------------
void printAll(cdbAbs *db) {
  vector<string> vgt = db->readGlobalTags();
  for (auto igt : vgt) {
    cout << "GT " << igt << endl;
    vector<string> tags = db->readTags(igt);
    map<string, vector<int>> iovs = db->readIOVs(tags);
    for (auto itt : iovs) {
      cout << " tag: " << itt.first << endl;
      for (auto ittt :  itt.second) {
        cout << "   iov " << ittt << " get payload " << ("tag_" + itt.first + "_iov_" + to_string(ittt)) << endl;
        payload pl = db->getPayload("tag_" + itt.first + "_iov_" + to_string(ittt));
        pl.print();
      }
    }
  }
  
  cout << "Test run record" << endl;
  Mu3eConditions *pDC = Mu3eConditions::instance();
  runRecord rr = pDC->getRunRecord(4001);
  cout << "runRecord:" << endl;
  cout << "----------------------------------------------------------------------" << endl;
  cout << rr.json() << endl;
  cout << "----------------------------------------------------------------------" << endl;
  
  return;
}
