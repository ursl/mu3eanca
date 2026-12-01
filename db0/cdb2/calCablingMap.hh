#ifndef CALCABLINGMAP_h
#define CALCABLINGMAP_h

#include "calAbs.hh"

#include <string>
#include <map>
#include <vector>

// ----------------------------------------------------------------------
// pixel cabling map class
// ----------------------------------------------------------------------
class calCablingMap : public calAbs {
public:

  calCablingMap() = default;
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
  // -- will be removed
  std::string makeBLOB(const std::map<unsigned int, std::vector<double>>&) override;
  void printBLOB(std::string, int verbosity = 1) override;
  std::string printBLOBString(std::string blob, int verbosity = 1) override;

  unsigned int getPixelGlobalChipID(unsigned int ascicid);
  unsigned int getPixelASCICID(unsigned int globalchipid);

  unsigned int getFibreGlobalChipID(unsigned int ascicid);
  unsigned int getFibreASCICID(unsigned int globalchipid);

  unsigned int getTileGlobalChipID(unsigned int ascicid);
  unsigned int getTileASCICID(unsigned int globalchipid);

  unsigned int getGenericGlobalChipID(unsigned int ascicid);
  unsigned int getGenericASCICID(unsigned int globalchipid);

  bool         getNextPixelID(unsigned int &ID);
  bool         getNextFibreID(unsigned int &ID);
  bool         getNextTileID(unsigned int &ID);
  bool         getNextID(TYPE type, unsigned int &ID);

  void         readJson(std::string filename);

  std::string getSchema() override {return fSchema;}
  size_t      getPayloadSize() const override {return fMapConstants.size();}

private:
  std::string fCablingMapTag{"cablingmap_"};
  std::string fSchema{"i_type,ui_ascicid,ui_globalchipid,i_nlink[i_det,i_off]"};


  struct constants {
    int type;
    unsigned int ascicid;
    unsigned int globalchipid;
    std::map<int, int> links;
  };
  // -- map<globalchipid, constants>
  //std::map<unsigned int, constants> fMapConstants;
  //std::map<unsigned int, constants>::iterator fMapConstantsIt{fMapConstants.end()};

  // -- need one for each enum TYPE (pixel, fibres, tiles, generic)
  std::map<int, std::map<unsigned int, constants>> fMapConstants;
  std::map<unsigned int, constants>::iterator fMapConstantsPixelIt;
  std::map<unsigned int, constants>::iterator fMapConstantsFibreIt;
  std::map<unsigned int, constants>::iterator fMapConstantsTileIt;
  std::map<unsigned int, constants>::iterator fMapConstantsGenericIt;
};

#endif