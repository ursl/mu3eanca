#ifndef CALEVENTSTUFFV3_h
#define CALEVENTSTUFFV3_h

#include "calAbs.hh"

#include <map>
#include <string>
#include <vector>

// ----------------------------------------------------------------------
// EventStuff class
// ----------------------------------------------------------------------
class calEventStuffV3 : public calAbs {
public:

  calEventStuffV3();
  calEventStuffV3(cdbAbs *db);
  calEventStuffV3(cdbAbs *db, std::string tag);
  ~calEventStuffV3();

  // -- For this payload, the only IOVs that make sense are ONE PAYLOAD PER RUN (because the 
  //    payload contain per-run information, e.g. EventData:endFrameData)
  // 
  // -- IMPORTANT: Before using this payload make sure that it is valid for the run you are looking at!  
  bool        isValid(int run) override {return run == fIovRun;}

  // -- direct accessors
  uint64_t startFrameEventData() {return fConstants.eventData.startFrameData;}
  uint64_t endFrameEventData() {return fConstants.eventData.endFrameData;}
  uint64_t firstFrameWithFEBProblems() {return fConstants.eventData.firstFrameWithFEBProblems;}

  uint64_t startFrameGoodPixelData() {return fConstants.pixelData.startFrameGoodData;}
  uint64_t endFrameGoodPixelData() {return fConstants.pixelData.endFrameGoodData;}
  uint64_t firstFrameWithFEBUnsortedPixelData() {return fConstants.pixelData.firstFrameWithFEBUnsortedHitData;}

  uint64_t startFrameGoodTileData() {return fConstants.tileData.startFrameGoodData;}
  uint64_t endFrameGoodTileData() {return fConstants.tileData.endFrameGoodData;}
  uint64_t firstFrameWithFEBUnsortedTileData() {return fConstants.tileData.firstFrameWithFEBUnsortedHitData;}

  uint64_t startFrameGoodFibreData() {return fConstants.fibreData.startFrameGoodData;}
  uint64_t endFrameGoodFibreData() {return fConstants.fibreData.endFrameGoodData;}
  uint64_t firstFrameWithFEBUnsortedFibreData() {return fConstants.fibreData.firstFrameWithFEBUnsortedHitData;}

  uint64_t n_ts() {return fConstants.eventData.n_ts;}
  uint64_t n_unexpected_ts() {return fConstants.eventData.n_unexpected_ts;}
  uint64_t n_midasEvent() {return fConstants.eventData.n_midasEvent;}
  uint64_t n_inv_dsin() {return fConstants.eventData.n_inv_dsin;}

  bool pixel_febs_ok() {return fConstants.pixelData.pixel_febs_ok;}
  uint64_t n_phit() {return fConstants.pixelData.n_phit;}
  uint64_t n_phit_dup() {return fConstants.pixelData.n_phit_dup;}
  std::string maskdirname() {return fConstants.pixelData.maskdirname;}
  bool maskdirname_ok() {return fConstants.pixelData.maskdirname_ok;}

  uint64_t n_thit() {return fConstants.tileData.n_thit;}
  bool tile_febs_ok() {return fConstants.tileData.tile_febs_ok;}

  uint64_t n_fhit() {return fConstants.fibreData.n_fhit;}
  bool fibre_febs_ok() {return fConstants.fibreData.fibre_febs_ok;}

  int n_deff() {return fConstants.daqData.n_deff;}
  double deff(const std::string& name);
  const std::vector<std::string>& deffNames() {return fConstants.daqData.deff_names;}
  const std::vector<double>& deffValues() {return fConstants.daqData.deff_values;}

  int n_link() {return fConstants.daqData.n_link;}
  double lvde(const std::string& name);
  const std::vector<std::string>& lvdeNames() {return fConstants.daqData.lvde_names;}
  const std::vector<double>& lvdeValues() {return fConstants.daqData.lvde_values;}

  double current_0() {return fConstants.magnetData.current_0;}
  double current_1() {return fConstants.magnetData.current_1;}

  double beam_shutter() {return fConstants.beamData.beam_shutter;}
  double proton_current() {return fConstants.beamData.proton_current;}
  std::string beamFilename() {return fConstants.beamData.filename;}

  int nInt() {return fConstants.reserveData.nInt;}
  int reserveInt(const std::string& name);
  // Insert name/value, or replace the value when name is already present.
  // Returns true when an existing entry was overwritten.
  bool setReserveInt(const std::string& name, int value);
  // Drop every reserveInt with this name, for any stored value. Returns how many were removed.
  int removeReserveInt(const std::string& name);
  const std::vector<std::string>& reserveIntNames() {return fConstants.reserveData.int_names;}
  const std::vector<int>& reserveIntValues() {return fConstants.reserveData.int_values;}

  int nUint64() {return fConstants.reserveData.nUint64;}
  uint64_t reserveUint64(const std::string& name);
  const std::vector<std::string>& reserveUint64Names() {return fConstants.reserveData.uint64_names;}
  const std::vector<uint64_t>& reserveUint64Values() {return fConstants.reserveData.uint64_values;}

  int nDouble() {return fConstants.reserveData.nDouble;}
  double reserveDouble(const std::string& name);
  // Insert name/value, or replace the value when name is already present.
  // Returns true when an existing entry was overwritten.
  bool setReserveDouble(const std::string& name, double value);
  const std::vector<std::string>& reserveDoubleNames() {return fConstants.reserveData.double_names;}
  const std::vector<double>& reserveDoubleValues() {return fConstants.reserveData.double_values;}

  std::string getName() override {return fEventStuffTag;}
  // 2 = eventstuffv2_, 3 = eventstuffv3_. Hash first, schema when the hash has neither name.
  int         eventStuffPayloadVersion(const std::string& schema, const std::string& hash) const;
  void        calculate(std::string hash) override;

  std::string makeBLOB() override;
  // -- eventstuffv2_ record: the twelve frame fields, and that schema
  std::string makeBLOB2() const;
  std::string getSchema2() const;
  // -- verbosity = -1 (all), 0 (no elements), n (n elements)
  void printBLOB(std::string, int verbosity = -1) override;
  std::string printBLOBString(std::string blob, int verbosity = -1) override;
  std::string readJSON(std::string filename);
  std::string getSchema() override {return fSchema;}
  size_t      getPayloadSize() const override {return 1;}

private:
  std::string fEventStuffTag{"eventstuffv3_"};

  // -- local and private
  struct constants {
    struct EventData {
      uint64_t startFrameData{0};
      uint64_t endFrameData{0xffffffffffffffff};
      uint64_t firstFrameWithFEBProblems{0xffffffffffffffff};
      uint64_t n_ts{0xffffffffffffffff};
      uint64_t n_unexpected_ts{0xffffffffffffffff};
      uint64_t n_midasEvent{0xffffffffffffffff};
      uint64_t n_inv_dsin{0xffffffffffffffff};
      } eventData;
    struct PixelData {
      uint64_t startFrameGoodData{0};
      uint64_t endFrameGoodData{0xffffffffffffffff};
      uint64_t firstFrameWithFEBUnsortedHitData{0xffffffffffffffff};
      bool pixel_febs_ok{false};
      uint64_t n_phit{0xffffffffffffffff};
      uint64_t n_phit_dup{0xffffffffffffffff};
      std::string maskdirname{"nada"};
      bool maskdirname_ok{false};
    } pixelData;
    struct TileData {
      uint64_t startFrameGoodData{0};
      uint64_t endFrameGoodData{0xffffffffffffffff};
      uint64_t firstFrameWithFEBUnsortedHitData{0xffffffffffffffff};
      uint64_t n_thit{0xffffffffffffffff};
      bool tile_febs_ok{false};
    } tileData;
    struct FibreData {
      uint64_t startFrameGoodData{0};
      uint64_t endFrameGoodData{0xffffffffffffffff};
      uint64_t firstFrameWithFEBUnsortedHitData{0xffffffffffffffff};
      uint64_t n_fhit{0xffffffffffffffff};
      bool fibre_febs_ok{false};
    } fibreData;
    struct DAQData {
      int n_deff{0};
      std::vector<std::string> deff_names;
      std::vector<double> deff_values;
      int n_link{0};
      std::vector<std::string> lvde_names;
      std::vector<double> lvde_values;
    } daqData;

    struct MagnetData {
      double current_0{-1.};
      double current_1{-1.};
    } magnetData;

    struct BeamData {
      double beam_shutter{-1.0};
      double proton_current{-1.0};
      std::string filename{"nada"};
    } beamData;

    struct ReserveData {
      int nInt{0};
      std::vector<std::string> int_names;
      std::vector<int> int_values;
      int nUint64{0};
      std::vector<std::string> uint64_names;
      std::vector<uint64_t> uint64_values;
      int nDouble{0};
      std::vector<std::string> double_names;
      std::vector<double> double_values;
    } reserveData;
  };

  // -- eventstuffv2_ payload, filled into the V3 constants. V3-only fields keep their defaults.
  void calculate2(std::string hash);
  std::string printBLOBString2(std::string blob, int verbosity) const;
  void readBLOB(std::vector<char>::iterator& it, constants& c);

  std::string fSchema{
    "eventdata.(ull_startframedata,ull_endframedata,ull_firstframewithfebproblems,ull_n_ts,ull_n_unexpected_ts,ull_n_midasevent,ull_n_inv_dsin)"
    ",pixeldata.(ull_startframegooddata,ull_endframegooddata,ull_firstframewithfebunsortedhitdata,b_pixel_febs_ok,ull_n_phit,ull_n_phit_dup,s_maskdirname,b_maskdirname_ok)"
    ",tiledata.(ull_startframegooddata,ull_endframegooddata,ull_firstframewithfebunsortedhitdata,ull_n_thit,b_tile_febs_ok)"
    ",fibredata.(ull_startframegooddata,ull_endframegooddata,ull_firstframewithfebunsortedhitdata,ull_n_fhit,b_fibre_febs_ok)"
    ",daqdata.(i_n_deff[,s_deff_name][,d_deff_value],i_n_link[,s_lvde_name][,d_lvde_value])"
    ",magnetdata.(d_current_0,d_current_1)"
    ",beamdata.(d_beam_shutter,d_proton_current,s_filename)"
    ",reservedata.(i_nint[,s_int_name][,i_int_value],i_nuint64[,s_uint64_name][,ull_uint64_value],i_ndouble[,s_double_name][,d_double_value])"
  };

  constants fConstants;
};

#endif
