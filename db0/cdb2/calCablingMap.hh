#ifndef CALCABLINGMAP_h
#define CALCABLINGMAP_h

#include "calAbs.hh"

#include <array>
#include <string>
#include <map>
#include <vector>

// ----------------------------------------------------------------------
// cabling map class
// ----------------------------------------------------------------------
class calCablingMap : public calAbs {
public:

  calCablingMap();
  calCablingMap(cdbAbs *db);
  calCablingMap(cdbAbs *db, std::string tag);
  ~calCablingMap();

  enum TYPE {
    PIXEL = 0,
    FIBRE = 1,
    TILE = 2,
    GENERIC = 3
  };
  static std::string getStringFromType(TYPE type);
  static TYPE getTypeFromString(std::string type);

  std::string getName() override {return fCablingMapTag;}
  void        calculate(std::string hash) override;

  std::string makeBLOB() override;
  void printBLOB(std::string, int verbosity = 1) override;
  std::string printBLOBString(std::string blob, int verbosity = 1) override;

  // -- -1: asicid is outside the table. After buildInverse, a missing payload entry maps to itself.
  int getPixelGlobalChipID(unsigned int asicid) const;
  unsigned int getPixelASICID(unsigned int globalchipid) const;

  int getFibreGlobalChipID(unsigned int asicid) const;
  unsigned int getFibreASICID(unsigned int globalchipid) const;

  int getTileGlobalChipID(unsigned int asicid) const;
  unsigned int getTileASICID(unsigned int globalchipid) const;

  int getGenericGlobalChipID(unsigned int asicid) const;
  unsigned int getGenericASICID(unsigned int globalchipid) const;

  void         readJson(std::string filename);

  std::string getSchema() override {return fSchema;}
  size_t      getPayloadSize() const override {return fMapConstants.size();}

private:
  std::string fCablingMapTag{"cablingmap_"};
  std::string fSchema{"i_type,ui_asicid,ui_globalchipid,i_nlink[i_det,i_off]"};


  struct constants {
    int type;
    unsigned int asicid;
    unsigned int globalchipid;
    std::map<int, int> links;
  };
  // -- keyed by globalchipid, one inner map per TYPE
  // -- fast asicid access uses fAsicToGlobal
  std::map<int, std::map<unsigned int, constants>> fMapConstants;

  // -- asicid -> globalchipid. 14-bit id, so 16384 slots.
  // -- Constructors leave -1. buildInverse fills every slot with the identity, then the payload entries.
  static constexpr unsigned int kAsicSlots = 16384;
  std::array<int, kAsicSlots> fAsicToGlobal[4];

  void resetAsicTables();
  void buildInverse();
  int globalFromAsic(int type, unsigned int asicid) const;
  unsigned int asicFromGlobal(int type, unsigned int globalchipid) const;
};

#endif
