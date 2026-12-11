#ifndef MU3ECONDITIONS_h
#define MU3ECONDITIONS_h

#include "runRecord.hh"
#include "cfgPayload.hh"

#include <map>
#include <string>
#include <vector>

class cdbAbs;
class calAbs;
class cdb;

// ----------------------------------------------------------------------
// Entry point to access/insert/manage all Mu3e conditions data
// ----------------------------------------------------------------------

class Mu3eConditions {
public:
  static Mu3eConditions* instance(std::string gt = "unset", cdbAbs *db = 0);

  // -- Answer whether to use the CDB and Mu3eConditions
  bool   useCDB() {return (fDB!=0);}

  // -- access to metadata (from DB)
  std::string                                  getGlobalTag() {return fGT;}
  virtual std::vector<std::string>             getGlobalTags() {return fGlobalTags;}
  virtual std::vector<std::string>             getTags(std::string filter = "unset");
  virtual std::vector<int>                     getIOVs(std::string t) {return fIOVs[t];}

  calAbs* createClass(std::string name);
  calAbs* createClass(std::string name, std::string tag);
  calAbs* createClassWithDB(std::string name, std::string tag, cdbAbs *db);

  void    localCalPayloads(std::string scals);
  void    localCfgPayloads(std::string scfgs);

  cdbAbs* getDB()               {return fDB;}
  void    setDB(cdbAbs *db)     {fDB = db;}
  void    setVerbosity(int v)   {fVerbose = v;}
  void    setPrintTiming(int v) {fPrintTiming = v;}

  void setRunNumber(int);
  int  getRunNumber() {return fRunNumber;}

  // -- access to runRecords
  runRecord getRunRecord(int irun);
  std::vector<std::string> getAllRunNumbers();

  // -- access to configs
  void        registerConf(std::string tag, cfgPayload c);
  std::string getConfString(std::string cfgName);
  std::string getConfStringWithHash(std::string cfgHash);

  void    registerCalibration(std::string tag, calAbs *c);
  void    printCalibrations();

  // -- get a calibration by name, standard accessor in 
  //    mu3eUtil/tools/src/mu3e/tools/cdb.h
  //    template <typename T> T* cdbCal(const std::string& name)
  calAbs* getCalibration(std::string name);

  // -- replace a calibration with a different tag 
  //    (e.g. pixelalignment_mcidealv6.1=2025CosmicsVtxOnly  -> pixelalignment_datav6.3=2025V1test
  //     name is the calibration type prefix (e.g. "pixelalignment_")
  //     replacementTag is the new tag to use for the calibration (e.g. "pixelalignment_datav6.3=2025V1test")
  bool    replaceCalibration(std::string name, std::string replacementTag);
  // -- replace a calibration with a different tag 
  //    search for the same class name (substring before the first '_' and replace that)
  bool    replaceCalibration(std::string replacementTag);


  std::map<std::string, calAbs*> getCalibrations() {return fCalibrations;}

  std::string  getHash(int irun, std::string tag);
  int          whichIOV(int run, std::string tag);


protected:
  Mu3eConditions(std::string gt, cdbAbs *);
  ~Mu3eConditions();

private:
  static Mu3eConditions* fInstance;
  cdbAbs *fDB;
  std::string fGT{"GT unset"};
  int fVerbose{0}, fPrintTiming{0};

  // -- could be replaced by IOV class
  int         fRunNumber{-1};

  // -- all global tags in the DB
  std::vector<std::string> fGlobalTags;
  // -- for the set global tag
  std::vector<std::string> fTags;
  // -- list of IOVs for each tag for the set GT
  std::map<std::string, std::vector<int>> fIOVs;

  // -- map of tag, calibration classes to be notified of update requirements
  std::map<std::string, calAbs*> fCalibrations;

  // -- map of tag, configs
  std::map<std::string, cfgPayload> fConfigs;
};

#endif
