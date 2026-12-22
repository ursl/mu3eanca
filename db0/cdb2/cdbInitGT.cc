#include <iostream>
#include <string.h>
#include <stdio.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <vector>
#include <sstream>
#include <dirent.h>  /// for directory reading
#include <iomanip>

#include <chrono>
#include <glob.h>

#include "cdbUtil.hh"
#include "base64.hh"
#include "cdbPayloadWriter.hh"

#include "calPixelAlignment.hh"
#include "calFibreAlignment.hh"
#include "calMppcAlignment.hh"
#include "calTileAlignment.hh"
#include "calPixelCablingMap.hh"
#include "calPixelQualityLMV2.hh"

#include "calDetSetupV1.hh"

using namespace std;

void writeInitialTag(string jsondir, string gt, string initialTag, string comment = "");
void insertIovTag(const std::string &jsondir, const std::string &tag, int insertRun /*-i*/, int removeRun /*-r*/, bool clear /*-c*/);

// Schema string from a payload JSON file. Empty if the file or key is missing.
static string payloadSchemaFromFile(const string& path) {
  ifstream INS(path);
  if (!INS.is_open()) return "";
  string s;
  getline(INS, s);
  const string key = "\"schema\"";
  size_t p = s.find(key);
  if (p == string::npos) return "";
  p = s.find(':', p + key.size());
  if (p == string::npos) return "";
  p = s.find('"', p);
  if (p == string::npos) return "";
  size_t q = s.find('"', p + 1);
  if (q == string::npos) return "";
  return s.substr(p + 1, q - p - 1);
}

// Borrowed fibrequalityv2_ payloads written before i_masked cannot be read.
static bool fibreQualityV2PayloadNeedsRewrite(const string& payloaddir, const string& tag) {
  string hash = "tag_" + tag + "_iov_1";
  string path = pathJoin(payloaddir, payloadSubPathFromHash(hash));
  if (!fileExists(path)) return true;
  string schema = payloadSchemaFromFile(path);
  return string::npos == schema.find("i_masked");
}

void exeV80(string jsondir, string /*ignore*/);
void exeV81(string jsondir, string /*ignore*/);
void exeV90(string jsondir, string gtstub);

// -x value -> workflow. Each entry binds the gtstub passed into exeV*.
using ExeWorkflow = void (*)(string jsondir);
const map<string, ExeWorkflow> exeWorkflow = {
  {"v8.0", [](string jsondir) { exeV80(jsondir, "ignored"); }},
  {"v8.1", [](string jsondir) { exeV81(jsondir, "ignored"); }},
  {"v9.0", [](string jsondir) { exeV90(jsondir, "v9.0"); }},
};

// ----------------------------------------------------------------------
// cdbInitGT 
// ---------
// The primary purpose is mcideal initialization (and to provide the ideal starting point for data GT?)
// Note: The initial payload for ANY GT should be perfect conditions. realistic starts for specific runs (determined in data analysis)
//       However, the geometric detector contents varies
//         - mcidealv6.5 with complete detector
//         - mcidealv6.5=2025 with VTX and complete(?) fibres and DS tiles
//         - mcidealv6.5=central3 with 3-layer central pixel 
//         - mcrealisticv6.5=2025 with VTX and complete(?) fibres and tiles, eventually smeared calibrations
//         - datav6.5=2025 
//
// Usage examples
// --------------
//
// -- create a global tag with all tags/payloads 
// merlin> ./bin/cdbInitGT -g mcidealv6.5 -j ~/data/mu3e/cdb 
//
// -- -x allows definition of complete workflows, adding e.g. a second iov
//    ./bin/cdbInitGT -x v9.0 -j ~/data/mu3e/test-cdb
// ----------------------------------------------------------------------

struct structGT {
  string gt;
  vector<string> tags;
  string comment;
  // Keyed by the tag string in .tags. A trailing '_' is rewritten to the
  // expanded tag name together with the tag itself.
  map<string, string> tagComments{};
  string rootfile;
  map<string, string> inputFiles{};
};



// ----------------------------------------------------------------------
int main(int argc, const char* argv[]) {
  
  // ----------------------------------------------------------------------
  // -- global tags
  // ----------------------------------------------------------------------
  map<string, structGT> iniStructGT = {
    // -- v9.0
    //    + pixelQualityLMV2
    //    + fibreQualityV2
    //    + cabling swap active, hence aligned geometry back to "proper" places as described by global chipID
    {"mcidealv9.0V0", {
      .gt = "mcidealv9.0V0",
      .tags = {"cablingmap_ideal", "detsetupv1_ideal", "eventstuffv3_ideal", 
               "fibrealignment_", "fibrequalityv2_ideal",
               "mppcalignment_", 
               "pixelalignment_", "pixelqualitylmv2_ideal", "pixelefficiency_ideal", "pixeltimecalibration_ideal", 
               "tilealignment_", "tilequality_ideal", "tiletimecalibration_ideal"},
      .comment = "Baseline for perfect v9. No deficiencies, all 100% efficient",
      .tagComments = {
        {"cablingmap_ideal", "Ideal cabling map"},
        {"detsetupv1_ideal", "Ideal with magnet turned on."},
        {"fibrequalityv2_ideal", "Perfect fibre detector with no deficiencies."},
        {"pixelqualitylmv2_ideal", "Perfect pixel detector with no deficiencies."},
        {"pixelefficiency_ideal", "Fully efficient for complete pixel detector."},
        {"pixeltimecalibration_ideal", "Pixel time calibration for the entire detector with zero shifts and uncertainties, i.e. no time walk corrections for ideal MC."},
        {"tilequality_ideal", "Perfect tile detector with no deficiencies."}
      },
      .rootfile = string(LOCALDIR) + "/ascii/mcidealv8.0-sim-beam.root",
      .inputFiles = {{"detsetupv1", string(LOCALDIR) + "/ascii/detector-detsetupv1-v9.0-MagnetOn.json"}}
    }},
    {"datav9.0=2026V0", {
      .gt = "datav9.0=2026V0",
      .tags = {"cablingmap_", "detsetupv1_", "eventstuffv3_", 
               "fibrealignment_", "fibrequalityv2_", 
               "mppcalignment_",    
               "pixelalignment_", "pixelqualitylmv2_", "pixelefficiency_", "pixeltimecalibration_", 
               "tilealignment_", "tilequality_", "tiletimecalibration_"},
      .comment = "Baseline for BVR 2027, with corrected swapped sensor IDs. DF alignment (retro-swapped). Back to MC ideal geometry for start. pixelQualityLMV2, cablingMap, eventstuffv3, fibreQualityV2",
      .tagComments = {
        {"cablingmap_", "Sensor cabling map for 2026 detector with swapped sensor IDs (swap active from run 9411 onwards)"},
        {"detsetupv1_", "Ideal with magnet field +1T"},
        {"eventstuffv3_", "includes NZ's corrected TS ranges"},
        {"fibrequalityv2_", "based on DQM detector_status w/ n_masked_ch, mean_offset, and set_pe"},      
        {"pixelalignment_", "Sensor geometries swapped back to original position (global chipIDs swapped instead) with alignment_test2026_v8_swapped_back.root"},
        {"pixelqualitylmv2_", "Corrected swapped chipIDs, includes tot- and toa-grade"},
        {"pixelefficiency_", "Placeholder"},
        {"pixeltimecalibration_", "Placeholder"},
        {"tilequality_", "based on DQM tile_status"},
        {"tiletimecalibration_", "Placeholder"},
      },
      .rootfile = string(LOCALDIR) + "/ascii/mcidealv8.0-sim-beam.root",
      .inputFiles = {{"detsetupv1", string(LOCALDIR) + "/ascii/detector-detsetupv1-v9.0-MagnetOn.json"}}
    }}, 
    {"mcrealisticv9.0=2026V0", {
      .gt = "mcrealisticv9=2026V0",
      .tags = {"cablingmap_ideal", "detsetupv1_", "eventstuffv3_datav9.0=2026V0", 
               "fibrealignment_", "fibrequalityv2_datav9.0=2026V0", 
               "mppcalignment_", 
               "pixelalignment_", "pixelefficiency_datav9.0=2026V0", "pixelqualitylmv2_datav9.0=2026V0", "pixeltimecalibration_", 
               "tilealignment_", "tilequality_datav9.0=2026V0",  "tiletimecalibration_", 
               },
      .comment = "Baseline for BVR 2027. pixelQualityLMV2, fibreQualityV2, eventstuffv3 (cablingMap not applied to MC)",
      .tagComments = {
        {"cablingmap_ideal", "Sensor cabling map for MC (no cable swaps in MC!)"},
        {"detsetupv1_", "Ideal with magnet field +1T"},
        {"eventstuffv3_datav9.0=2026V0", "includes NZ's corrected TS ranges (but not really useful in MC!)"},
        {"fibrequalityv2_datav9.0=2026V0", "based on DQM detector_status w/ n_masked_ch, mean_offset, and set_pe"},
        {"pixelalignment_", "Ideal geometry (edb93c3, in the absence of misaligned geometry)"},
        {"pixelefficiency_datav9.0=2026V0", "Placeholder"},
        {"pixelqualitylmv2_datav9.0=2026V0", "Corrected swapped chipIDs, includes tot- and toa-grade"},
        {"pixeltimecalibration_", "Placeholder"},
        {"tilequality_datav9.0=2026V0", "based on DQM detector status"},
        {"tiletimecalibration_", "Placeholder"},
      },
      .rootfile = string(LOCALDIR) + "/ascii/mcrealisticv8.0-sim-conf17.root",
      .inputFiles = {{"detsetupv1", string(LOCALDIR) + "/ascii/detector-detsetupv1-v9.0-MagnetOn.json"}}
    }},

    // -- v8.1 dead end?
    //    + eventstuffV3
    //    + cablingMap
    {"mcidealv8.1V0", {
      .gt = "mcidealv8.1V0",
      .tags = {"cablingmap_ideal", "detsetupv1_ideal", "eventstuffv3_ideal", 
               "fibrealignment_", "fibrequality_ideal",
               "mppcalignment_", 
               "pixelalignment_", "pixelqualitylm_ideal", "pixelefficiency_ideal", "pixeltimecalibration_ideal", 
               "tilealignment_", "tilequality_ideal", "tiletimecalibration_ideal"},
      .comment = "Geometry (L3 rotations)/mppcID corrections for MC ideal (=complete) detector. No deficiencies, all 100% efficient",
      .tagComments = {
        {"cablingmap_ideal", "Ideal cabling map"},
        {"detsetupv1_ideal", "Ideal with magnet turned on."},
        {"fibrequality_ideal", "Perfect fibre detector with no deficiencies."},
        {"pixelqualitylm_ideal", "Perfect pixel detector with no deficiencies."},
        {"pixelefficiency_ideal", "Fully efficient for complete pixel detector."},
        {"pixeltimecalibration_ideal", "Pixel time calibration for the entire detector with zero shifts and uncertainties, i.e. no time walk corrections for ideal MC."},
        {"tilequality_ideal", "Perfect tile detector with no deficiencies."}
      },
      .rootfile = string(LOCALDIR) + "/ascii/mcidealv8.0-sim-beam.root",
      .inputFiles = {}
    }},
    {"datav8.1=2026V0", {
      .gt = "datav8.1=2026V0",
      .tags = {"cablingmap_", "detsetupv1_datav7.1=2026V0", "eventstuffv3_datav7.1=2026V0", 
               "fibrealignment_", "fibrequality_", 
               "mppcalignment_",    
               "pixelalignment_", "pixelqualitylm_datav7.1=2026V1", "pixelefficiency_", "pixeltimecalibration_", 
               "tilealignment_", "tilequality_", "tiletimecalibration_"},
      .comment = "Sensor geometry + swaps + DF alignment + mppcID correction for 2026 detector",
      .tagComments = {
        {"eventstuffv2_datav7.1=2026V0", "IOV 1 is the ideal eventstuffv2 input."}
      },
      .rootfile = string(LOCALDIR) + "/ascii/correctedAlignment2026Final.root",
      .inputFiles = {}
    }}, 
    {"mcrealisticv8.1=2026V0", {
      .gt = "mcrealisticv8.1=2026V0",
      .tags = {"cablingmap_", "detsetupv1_datav7.1=2026V0", "eventstuffv3_datav7.1=2026V0", 
               "fibrealignment_", "fibrequality_datav8.0=2026V0", 
               "mppcalignment_", 
               "pixelalignment_", "pixelefficiency_datav8.0=2026V0", "pixelqualitylm_datav7.1=2026V1", "pixeltimecalibration_", 
               "tilealignment_", "tilequality_datav8.0=2026V0",  "tiletimecalibration_", 
               },
      .comment = "Geometry (L3 rotation)/mppcID corrections for MC realistic 2026 detector. Should describe 2026 data",
      .tagComments = {
        {"eventstuffv2_datav7.1=2026V0", "IOV 1 is the ideal eventstuffv2 input."}
      },
      .rootfile = string(LOCALDIR) + "/ascii/mcrealisticv8.0-sim-conf17.root",
      .inputFiles = {}
    }},
    // -- v8.0 
    {"mcidealv8.0V0", {
      .gt = "mcidealv8.0V0",
      .tags = {"detsetupv1_ideal", "eventstuffv2_ideal", 
               "fibrealignment_", "fibrequality_ideal",
               "mppcalignment_", 
               "pixelalignment_", "pixelqualitylm_ideal", "pixelefficiency_ideal", "pixeltimecalibration_ideal", 
               "tilealignment_", "tilequality_ideal", "tiletimecalibration_ideal"},
      .comment = "Geometry (L3 rotations)/mppcID corrections for MC ideal (=complete) detector. No deficiencies, all 100% efficient",
      .tagComments = {
        {"detsetupv1_ideal", "Ideal with magnet turned on."},
        {"eventstuffv2_ideal", "Ideal eventstuffv2: no frame limits."},
        {"fibrequality_ideal", "Perfect fibre detector with no deficiencies."},
        {"pixelalignment_", "Geometry (L3 rotations) corrections for MC ideal detector "},
        {"pixelqualitylm_ideal", "Perfect pixel detector with no deficiencies."},
        {"pixelefficiency_ideal", "Fully efficient for complete pixel detector."},
        {"pixeltimecalibration_ideal", "Pixel time calibration for the entire detector with zero shifts and uncertainties, i.e. no time walk corrections for ideal MC."},
        {"mppcalignment_", "Correct MPPC IDs as in det r/o (TK correctedAlignment2026Final.root)"},
        {"tilequality_ideal", "Perfect tile detector with no deficiencies."}
      },
      .rootfile = string(LOCALDIR) + "/ascii/mcidealv8.0-sim-beam.root",
      .inputFiles = {}
    }},
    {"datav8.0=2026V0", {
      .gt = "datav8.0=2026V0",
      .tags = {"detsetupv1_datav7.1=2026V0", "eventstuffv2_datav7.1=2026V0", 
               "fibrealignment_", "fibrequality_", 
               "mppcalignment_",    
               "pixelalignment_", "pixelqualitylm_datav7.1=2026V1", "pixelefficiency_", "pixeltimecalibration_", 
               "tilealignment_", "tilequality_", "tiletimecalibration_"},
      .comment = "Sensor geometry + swaps + DF alignment + mppcID correction for 2026 detector",
      .tagComments = {
        {"eventstuffv2_datav7.1=2026V0", "IOV 1 is the ideal eventstuffv2 input."},
        {"pixelalignment_", "Swapped sensor geometry correction with correctedAlignment2026Final.root (TK) and alignment_test2026_v8.root by DF"}
      },
      .rootfile = string(LOCALDIR) + "/ascii/correctedAlignment2026Final.root",
      .inputFiles = {}
    }}, 
    {"mcrealisticv8.0=2026V0", {
      .gt = "mcrealisticv8.0=2026V0",
      .tags = {"detsetupv1_datav7.1=2026V0", "eventstuffv2_datav7.1=2026V0", 
               "fibrealignment_", "fibrequality_datav8.0=2026V0", 
               "mppcalignment_", 
               "pixelalignment_", "pixelefficiency_datav8.0=2026V0", "pixelqualitylm_datav7.1=2026V1", "pixeltimecalibration_", 
               "tilealignment_", "tilequality_datav8.0=2026V0",  "tiletimecalibration_", 
               },
      .comment = "Geometry (L3 rotation)/mppcID corrections for MC realistic 2026 detector. Should describe 2026 data",
      .tagComments = {
        {"eventstuffv2_datav7.1=2026V0", "IOV 1 is the ideal eventstuffv2 input."},
        {"pixelalignment_", "Geometry (L3 rotations) corrections for MC realistic 2026 detector "},
        {"mppcalignment_", "Correct MPPC IDs as in det r/o (TK correctedAlignment2026Final.root)"}
      },
      .rootfile = string(LOCALDIR) + "/ascii/mcrealisticv8.0-sim-conf17.root",
      .inputFiles = {}
    }},
    // -- v6.5
    {"mcidealv6.5", {
      .gt = "mcidealv6.5",
      .tags = {"pixelalignment_", "fibrealignment_", "tilealignment_", "mppcalignment_", 
               "pixelqualitylm_", "fibrequality_ideal", "tilequality_ideal", 
               "pixelefficiency_ideal", "pixeltimecalibration_", 
               "eventstuffv1_ideal", "detsetupv1_"},
      .comment = "MC ideal (=complete) detector geometry v6.5. No deficiencies, all 100% efficient. No time-walk corrections (zero shift and uncertainty).",
      .tagComments = {
        {"pixelalignment_", "Ideal detector geometry with pixel alignment using MC truth from v6.5."},
        {"fibrealignment_", "Ideal detector geometry with fibre alignment using MC truth from v6.5."},
        {"tilealignment_", "Ideal detector geometry with tile alignment using MC truth from v6.5."},
        {"mppcalignment_", "Ideal detector geometry with mppc alignment using MC truth from v6.5."},
        {"fibrequality_ideal", "Perfect fibre detector with no deficiencies."},
        {"tilequality_ideal", "Perfect tile detector with no deficiencies."},
        {"pixelefficiency_ideal", "Fully efficient for complete pixel detector."},
        {"pixeltimecalibration_ideal", "Pixel time calibration for the entire detector with zero shifts and uncertainties, i.e. no time walk corrections for ideal MC."},
        {"eventstuffv1_ideal", "No limitations to time stamps."}
      },
      .rootfile = string(LOCALDIR) + "/ascii/mu3e_alignment_mcidealv6.5.root",
      .inputFiles = {}
    }},
    {"mcidealv6.5=2025", {
      .gt = "mcidealv6.5=2025",
      .tags = {"pixelalignment_", "fibrealignment_", "tilealignment_", "mppcalignment_", 
               "pixelqualitylm_", "fibrequality_", "tilequality_", 
               "pixelefficiency_", "pixeltimecalibration_", 
               "eventstuffv1_ideal", "detsetupv1_"},
      .comment = "MC ideal 2025 detector geometry v6.5 (VTX + DS tiles + all fibres). No deficiencies, all 100% efficient. No time-walk corrections (zero shift and uncertainty).",
      .tagComments = {
        {"pixelalignment_", "Ideal detector geometry (VTX and complete fibres and tiles) with pixel alignment using MC truth from v6.5."},
        {"eventstuffv1_ideal", "No limitations to time stamps."}
      },
      .rootfile = string(LOCALDIR) + "/ascii/mu3e_alignment_mcidealv6.5.root",
      .inputFiles = {}
    }},
    {"mcidealv6.5=2026", {
      .gt = "mcidealv6.5=2026",
      .tags = {"pixelalignment_", "fibrealignment_", "tilealignment_", "mppcalignment_", 
               "pixelqualitylm_", "fibrequality_", "tilequality_", 
               "pixelefficiency_", "pixeltimecalibration_", 
               "eventstuffv1_ideal", "detsetupv1_"},
      .comment = "MC ideal 2026 detector geometry v6.5 (VTX + central L3 + DS tiles + all fibres). No deficiencies, all 100% efficient. No time-walk corrections (zero shift and uncertainty).",
      .tagComments = {
        {"eventstuffv1_ideal", "No limitations to time stamps."}
      },
      .rootfile = string(LOCALDIR) + "/ascii/mu3e_alignment_mcidealv6.5.root",
      .inputFiles = {}
    }},
    {"mcrealisticv6.5=2025V0", {
      .gt = "mcrealisticv6.5=2025V0",
      .tags = {"pixelalignment_mcidealv6.5=2025", "fibrealignment_mcidealv6.5=2025", "tilealignment_mcidealv6.5=2025", "mppcalignment_mcidealv6.5=2025", 
               "pixelqualitylm_datav6.5=2025V0", "fibrequality_datav6.3=2025V0", "tilequality_datav6.3=2025V0", 
               "pixelefficiency_datav6.5=2025V0", "pixeltimecalibration_", 
               "eventstuffv1_ideal", "detsetupv1_"},
      .comment = "MC realistic 2025 detector conditions with *placeholder* MC (no) smearing. Ideal 2025 geometries using MC truth from v6.5 (VTX + DS tiles + all fibres). Starting point for analysis of MC simulation data.",
      .tagComments = {
        {"pixelalignment_mcidealv6.5=2025", "Ideal detector geometry (VTX and complete fibres and tiles) with pixel alignment using MC truth from v6.5."},
        {"eventstuffv1_ideal", "No limitations to time stamps."}
      },
      .rootfile = string(LOCALDIR) + "/ascii/mu3e_alignment_mcidealv6.5.root",
      .inputFiles = {}
    }}
  };
  
  // -- complete the tags by replacing trailing _ with the _GT.
  // A comment keyed by that stub moves to the expanded name.
  for (auto &its: iniStructGT) {
    auto &it = its.second.tags;
    auto &comments = its.second.tagComments;
    for (unsigned int i = 0; i < it.size(); i++) {
      if (!it[i].empty() && it[i].back() == '_') {
        string expanded = it[i] + its.first;
        auto ic = comments.find(it[i]);
        if (ic != comments.end()) {
          comments[expanded] = ic->second;
          comments.erase(ic);
        }
        it[i] = expanded;
      }
    }
  } 
  
  // ----------------------------------------------------------------------
  // -- REAL START
  // ----------------------------------------------------------------------

  // -- command line arguments
  string jsondir("~/data/mu3e/test-cdb");
  string gt("");
  string execute("");
  for (int i = 0; i < argc; i++) {
    if (!strcmp(argv[i], "-j"))  {jsondir    = argv[++i];}
    if (!strcmp(argv[i], "-g"))  {gt         = argv[++i];}
    if (!strcmp(argv[i], "-x"))  {execute    = argv[++i];}
  }

  // opendir and ofstream leave '~' literal. system("mkdir -p ...") runs a
  // shell, which expands it, so the 0000 block dir is created under $HOME
  // while the payload is opened at a path that does not exist.
  if (!jsondir.empty() && jsondir[0] == '~') {
    const char *home = getenv("HOME");
    if (home && home[0] != '\0' && (jsondir.size() == 1 || jsondir[1] == '/')) {
      jsondir = string(home) + jsondir.substr(1);
    }
  }
  
  cout << "===============" << endl;
  cout << "== cdbInitGT ==" << endl;
  cout << "===============" << endl;
  cout << "== installing in directory " << jsondir << endl;
  cout << "== global tag " << gt << endl;
  cout << "== json directory " << jsondir << endl;
  
  // -- check whether directories for JSONs already exist
  vector<string> testdirs{jsondir,
    jsondir + "/globaltags",
    jsondir + "/tags",
    jsondir + "/payloads",
    jsondir + "/runrecords",
    jsondir + "/configs",
  };
  
  for (auto it: testdirs) {
    DIR *folder = opendir(it.c_str());
    if (folder == NULL) {
      cout << "creating " << it << endl;
      system(string("mkdir -p " + it).c_str());
    } else {
      closedir(folder);
    }
  }
  
  // -- execute commands
  if (!execute.empty()) {
    auto it = exeWorkflow.find(execute);
    if (it == exeWorkflow.end()) {
      cout << "don't know what to do with " << execute << endl;
      return 0;
    }
    it->second(jsondir);
    return 0;
  }




  ofstream JS;
  
  string jdir  = jsondir + "/globaltags";
  
  // -- write GT
  for (auto its : iniStructGT) {
    if (its.first != gt) continue;
    vector<string> arrayBuilder;
    for (auto it : its.second.tags) {
      string tag = ('_' == it.back()? it + its.first: it);
      arrayBuilder.push_back(tag);
    }
    sort(arrayBuilder.begin(), arrayBuilder.end());
    stringstream sstr;
    sstr << "{ \"gt\" : \"" << its.first << "\", \"tags\" : ";
    sstr << jsFormat(arrayBuilder);
    sstr << ", \"comment\" : \"" << escapeJsonString(its.second.comment) << "\"";
    sstr << " }" << endl;
    
    JS.open(jdir + "/" + its.first);
    JS << sstr.str();
    JS.close();
    cout << sstr.str();
  }

  
  cdbPayloadWriter writer;
  string payloaddir = jsondir + "/payloads";
  
  string gtall("unset"); 
  string tagLabel = gt; 
  for (auto its : iniStructGT) {
    if (gt != its.first) continue;
    cout << "************* processing global tag " << its.first << " and gt = " << gt << endl;
    cout << "cdbInitGT: alignment root file " << its.second.rootfile << endl;
    // datav8.0=2026V0 -> "2026". A name without =YYYY stays "all" (full detector).
    // Used for alignment, cabling map, and the ideal quality, efficiency, and time-calibration tags.
    string payloadMode = "all";
    size_t eq = gt.find('=');
    if (eq != string::npos && eq + 4 <= gt.size()) {
      string year = gt.substr(eq + 1, 4);
      if (year.size() == 4
          && year[0] >= '0' && year[0] <= '9'
          && year[1] >= '0' && year[1] <= '9'
          && year[2] >= '0' && year[2] <= '9'
          && year[3] >= '0' && year[3] <= '9') {
        payloadMode = year;
      }
    }
    cout << "cdbInitGT: payload mode " << payloadMode << endl;
    for (auto it2 : its.second.tags) {
      tagLabel = it2.substr(it2.rfind('_') + 1);
      cout << "*** tagLabel = " << tagLabel << " it2 = " << it2 << " its.first = " << its.first << endl;

      // A tag whose name ends with this GT is owned by it and is rewritten, so a
      // corrected alignment root file replaces the previous mppc/sensor IDs.
      // A borrowed or shared tag (fibrequality_ideal, another GT's alignment)
      // is left in place, unless a fibrequalityv2_ payload still lacks i_masked.
      bool owned = its.first.size() <= it2.size()
          && it2.compare(it2.size() - its.first.size(), its.first.size(), its.first) == 0;
      if (!owned && cdbTagOrPayloadTreeExists(jsondir, payloaddir, it2)) {
        bool rewriteFibreV2 = (string::npos != it2.find("fibrequalityv2_"))
            && fibreQualityV2PayloadNeedsRewrite(payloaddir, it2);
        if (!rewriteFibreV2) {
          cout << "cdbInitGT: skip tag \"" << it2 << "\" (existing " << jsondir << "/tags/" << it2
               << " and/or " << payloaddir << "/" << it2 << "/)" << endl;
          continue;
        }
        cout << "cdbInitGT: rewrite tag \"" << it2 << "\" (payload schema lacks i_masked)" << endl;
      }

      // A GT with a root file uses it for every alignment tag. The CSV names
      // are the fallback for a GT that has none.
      bool RF = !its.second.rootfile.empty();
      string asciiFilename("");
      
      if (string::npos != it2.find("pixelalignment_")) {
        if (RF) {
          asciiFilename = its.second.rootfile;
        } else {
          asciiFilename = string(LOCALDIR) + "/ascii/sensors-" + tagLabel + ".csv";
        }
        cout << "cdbInitGT: " << it2 << " from " << asciiFilename << endl;
        writer.writeAlignmentPayloads(payloaddir, tagLabel, it2, asciiFilename, its.second.tagComments[it2], 1, payloadMode);
        writeInitialTag(jsondir, gt, it2, its.second.tagComments[it2]);
      }
      
      if (string::npos != it2.find("tilealignment_")) {
        if (RF) {
          asciiFilename = its.second.rootfile;
        } else {
          asciiFilename = string(LOCALDIR) + "/ascii/tiles-" + tagLabel + ".csv";
        }
        cout << "cdbInitGT: " << it2 << " from " << asciiFilename << endl;
        writer.writeAlignmentPayloads(payloaddir, tagLabel, it2, asciiFilename, its.second.tagComments[it2], 1, payloadMode);
        writeInitialTag(jsondir, gt, it2, its.second.tagComments[it2]);
      }
      
      if (string::npos != it2.find("fibrealignment_")) {
        if (RF) {
          asciiFilename = its.second.rootfile;
        } else {
          asciiFilename = string(LOCALDIR) + "/ascii/fibres-" + tagLabel + ".csv";
        }
        cout << "cdbInitGT: " << it2 << " from " << asciiFilename << endl;
        writer.writeAlignmentPayloads(payloaddir, tagLabel, it2, asciiFilename, its.second.tagComments[it2], 1, payloadMode);
        writeInitialTag(jsondir, gt, it2, its.second.tagComments[it2]);
      }
      
      if (string::npos != it2.find("mppcalignment_")) {
        if (RF) {
          asciiFilename = its.second.rootfile;
        } else {
          asciiFilename = string(LOCALDIR) + "/ascii/mppcs-" + tagLabel + ".csv";
        }
        cout << "cdbInitGT: " << it2 << " from " << asciiFilename << endl;
        writer.writeAlignmentPayloads(payloaddir, tagLabel, it2, asciiFilename, its.second.tagComments[it2], 1, payloadMode);
        writeInitialTag(jsondir, gt, it2, its.second.tagComments[it2]);
      }
            
      if (string::npos != it2.find("pixelqualitylmv2_")) {
        asciiFilename = string(LOCALDIR) + "/tmp-pixelqualitylmv2-" + tagLabel + ".csv";
        writer.writePixelQualityLMV2IdealInput(asciiFilename, payloadMode);
        writer.writePixelQualityLMV2Payloads(payloaddir, tagLabel, asciiFilename, its.second.tagComments[it2], 1);
        writeInitialTag(jsondir, gt, it2, its.second.tagComments[it2]);
        //remove(asciiFilename.c_str());
      }


      if (string::npos != it2.find("fibrequalityv2_")) {
        asciiFilename = string(LOCALDIR) + "/tmp-fibrequalityv2-" + tagLabel + ".csv";
        writer.writeFibreQualityV2IdealInput(asciiFilename, payloadMode);
        writer.writeFibreQualityV2Payloads(payloaddir, tagLabel, asciiFilename, its.second.tagComments[it2], 1);
        writeInitialTag(jsondir, gt, it2, its.second.tagComments[it2]);
        //remove(asciiFilename.c_str());
      }

      if (string::npos != it2.find("fibrequality_")) {  
        asciiFilename = string(LOCALDIR) + "/tmp-fibrequality-" + tagLabel + ".csv";
        writer.writeFibreQualityIdealInput(asciiFilename, payloadMode);
        writer.writeFibreQualityPayloads(payloaddir, tagLabel, asciiFilename, its.second.tagComments[it2], 1);
        writeInitialTag(jsondir, gt, it2, its.second.tagComments[it2]);
        //remove(asciiFilename.c_str());
      }
      
      if (string::npos != it2.find("tilequality_")) {
        asciiFilename = string(LOCALDIR) + "/tmp-tilequality-" + tagLabel + ".json";
        writer.writeTileQualityIdealInput(asciiFilename, payloadMode);
        writer.writeTileQualityPayloads(payloaddir, tagLabel, asciiFilename, its.second.tagComments[it2], 1);
        writeInitialTag(jsondir, gt, it2, its.second.tagComments[it2]);
        //remove(asciiFilename.c_str());
      }
      
      if (string::npos != it2.find("detsetupv1_")) {
        string inputFile = its.second.inputFiles["detsetupv1"];
        writer.writeDetSetupV1Payloads(payloaddir, tagLabel, inputFile, its.second.tagComments[it2], 1);
        writeInitialTag(jsondir, gt, it2, its.second.tagComments[it2]);
      }
      
      if (string::npos != it2.find("eventstuffv1_")) {
        writer.writeEventStuffV1Payloads(payloaddir, tagLabel, string(LOCALDIR) + "/ascii/eventstuff-ideal.json", its.second.tagComments[it2], 1);
        writeInitialTag(jsondir, gt, it2, its.second.tagComments[it2]);
      }

      // IOV 1 of a data tag is the ideal input; later runs are added separately.
      if (string::npos != it2.find("eventstuffv2_")) {
        writer.writeEventStuffV2Payloads(payloaddir, tagLabel, string(LOCALDIR) + "/ascii/eventstuffv2-ideal.json", its.second.tagComments[it2], 1);
        writeInitialTag(jsondir, gt, it2, its.second.tagComments[it2]);
      }

      if (string::npos != it2.find("eventstuffv3_")) {
        writer.writeEventStuffV3Payloads(payloaddir, tagLabel, string(LOCALDIR) + "/ascii/eventstuffv3-ideal.json", its.second.tagComments[it2], 1);
        writeInitialTag(jsondir, gt, it2, its.second.tagComments[it2]);
      }


      if (string::npos != it2.find("pixelefficiency_")) {
        asciiFilename = string(LOCALDIR) + "/tmp-pixelefficiency-" + tagLabel + ".csv";
        writer.writePixelEfficiencyIdealInput(asciiFilename, payloadMode);
        writer.writePixelEfficiencyPayloads(payloaddir, tagLabel, asciiFilename, its.second.tagComments[it2], 1);
        writeInitialTag(jsondir, gt, it2, its.second.tagComments[it2]);
        //remove(asciiFilename.c_str());
      }
      
      if (string::npos != it2.find("pixeltimecalibration_")) {
        asciiFilename = string(LOCALDIR) + "/tmp-pixeltimecalibration-" + tagLabel + ".calib";
        writer.writePixelTimeCalibrationIdealInput(asciiFilename, payloadMode);      
        writer.writePixelTimeCalibrationPayloads(payloaddir, tagLabel, asciiFilename, its.second.tagComments[it2], 1);
        writeInitialTag(jsondir, gt, it2, its.second.tagComments[it2]);
        //remove(asciiFilename.c_str());
      }

      // Zero offsets and timewalk. payloadMode selects the tiles.
      if (string::npos != it2.find("tiletimecalibration_")) {
        asciiFilename = string(LOCALDIR) + "/tmp-tiletimecalibration-" + tagLabel + ".json";
        writer.writeTileTimeCalibrationIdealInput(asciiFilename, payloadMode);
        writer.writeTileTimeCalibrationPayloads(payloaddir, tagLabel, asciiFilename, its.second.tagComments[it2], 1);
        writeInitialTag(jsondir, gt, it2, its.second.tagComments[it2]);
        //remove(asciiFilename.c_str());
      }

      // IOV 1 is the ideal map reduced to this GT. The 2026 sensor swap is a later IOV.
      // Only the ideal tag rewrites the shared ideal file; a data tag keeps its own comment on the payload.
      if (string::npos != it2.find("cablingmap_")) {
        asciiFilename = string(LOCALDIR) + "/ascii/cablingMap-ideal.json";
        if (it2.find("cablingmap_ideal") == 0) {
          writer.writeCablingMapIdealInput(asciiFilename, its.second.tagComments[it2]);
        }
        writer.writeCablingMapPayloads(payloaddir, tagLabel, asciiFilename, its.second.tagComments[it2], 1, payloadMode);
        writeInitialTag(jsondir, gt, it2, its.second.tagComments[it2]);
      }
      
    }
  }  
  
  return 0;
}


// ----------------------------------------------------------------------
void writeInitialTag(string jsondir, string gt, string initialTag, string comment) {
  cout << "writeInitialTag: " << initialTag << " for GT " << gt << " with comment " << comment 
       << " and jsondir " << jsondir << endl;
  // -- and the tag/IOVs
  string tag = initialTag;// + gt;
  stringstream sstr;
  sstr << "  { \"tag\" : \"" << tag << "\", \"iovs\" : ";
  vector<int> iovs{1};
  sstr << jsFormat(iovs);
  string lcomment = "Created (initially) for GT " + gt;
  if (!comment.empty()) {
    sstr << ", \"comment\" : \"" << escapeJsonString(comment + " " + lcomment) << "\"";
  } else {
    sstr << ", \"comment\" : \"" << escapeJsonString(lcomment) << "\"";
  }
  sstr << " }" << endl;
  cout << sstr.str();
  ofstream ONS;
  ONS.open(jsondir + "/tags/" + tag);
  if (ONS.fail()) {
    cout << "Error failed to open " << jsondir + "/tags/" + tag << endl;
  }
  ONS << sstr.str();
  cout << sstr.str();
  ONS.close();
}


// ----------------------------------------------------------------------
// Translated from  run2025/scripts/insertIovTag into C++
// Reads jsondir/tags/<tag>, updates the IOV list by inserting (-i) or
// removing (-r) a run, or clears to single '1' when clear (-c) is true.
// Writes a .bac backup and rewrites the file in compact JSON.
void insertIovTag(const std::string &jsondir, const std::string &tag, int insertRun, int removeRun, bool clear) {
  const std::string file = jsondir + "/tags/" + tag;
  
  // Read whole file
  std::ifstream in(file);
  if (!in) {
    std::cerr << "insertIovTag: Cannot open ->" << file << "<-" << std::endl;
    return;
  }
  std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  in.close();
  
  // Extract optional comment before normalizing
  std::string comment;
  std::string commentVal = jsonGetString(content, "comment");
  if (!commentVal.empty() && commentVal.find("parseError") == std::string::npos) {
    comment = commentVal;
  }
  
  // Remove spaces and newlines to simplify parsing
  content.erase(std::remove(content.begin(), content.end(), '\n'), content.end());
  content.erase(std::remove(content.begin(), content.end(), ' '), content.end());
  
  // Find the iovs array between '[' and ']'
  std::vector<int> runs;
  size_t lbr = content.find("[");
  size_t rbr = content.find("]", lbr == std::string::npos ? 0 : lbr + 1);
  if (lbr != std::string::npos && rbr != std::string::npos && rbr > lbr) {
    std::string arr = content.substr(lbr + 1, rbr - lbr - 1);
    std::stringstream ss(arr);
    std::string tok;
    while (std::getline(ss, tok, ',')) {
      if (!tok.empty()) {
        try { runs.push_back(std::stoi(tok)); } catch (...) {}
      }
    }
  }
  
  // Modify runs per options
  if (removeRun > 0) {
    std::vector<int> filtered;
    filtered.reserve(runs.size());
    for (int r : runs) if (r != removeRun) filtered.push_back(r);
    runs.swap(filtered);
  } else if (insertRun > 0) {
    // Insert keeping ascending order and unique
    bool inserted = false;
    for (auto it = runs.begin(); it != runs.end(); ++it) {
      if (*it == insertRun) { inserted = true; break; }
      if (insertRun < *it) { runs.insert(it, insertRun); inserted = true; break; }
    }
    if (!inserted) runs.push_back(insertRun);
  }
  
  // Backup existing file
  {
    std::ifstream src(file, std::ios::binary);
    std::ofstream dst(file + ".bac", std::ios::binary);
    if (src && dst) dst << src.rdbuf();
  }
  
  // Write back
  std::ofstream out(file);
  if (!out) {
    std::cerr << "insertIovTag: Cannot open " << file << " for output" << std::endl;
    return;
  }
  out << "{\"tag\":\"" << tag << "\", \"iovs\": [";
  if (clear) {
    out << 1;
  } else {
    for (size_t i = 0; i < runs.size(); ++i) {
      out << runs[i];
      if (i + 1 < runs.size()) out << ", ";
    }
  }
  out << "]";
  if (!comment.empty()) {
    out << ", \"comment\":\"" << escapeJsonString(comment) << "\"";
  }
  out << "}\n";
  out.close();
  
  // Optional: log
  std::cout << "insertIovTag: " << tag << ": ";
  for (size_t i = 0; i < runs.size(); ++i) {
    std::cout << runs[i] << (i + 1 < runs.size() ? " " : "\n");
  }
}


// ----------------------------------------------------------------------
void exeV80(string jsondir, string /*ignore*/) {
  cout << "executing v8.0" << endl;
  string command = "./bin/cdbInitGT -g datav8.0=2026V0 -j " + jsondir;
  system(command.c_str());
  command = "./bin/cdbInitGT -g mcrealisticv8.0=2026V0 -j " + jsondir;
  system(command.c_str());
  command = "./bin/cdbInitGT -g mcidealv8.0V0 -j " + jsondir;
  system(command.c_str());

  // -- manually add DF's alignment payload
  command = "./bin/cdbRunPayloadWriter -m 2026 -c pixelalignment ";
  command += "-f ascii/alignment_test2026_v8.root ";
  command += "-a \"DF alignment from 2026/11/24 (alignment_test2026_v8.root)\" ";
  command += "-p " + jsondir + "/payloads ";
  command += "-t datav8.0=2026V0 -i 9411";
  system(command.c_str());

  // -- manually add corresponding IOV into tag
  command = "./bin/cdbInsertIovTag -t pixelalignment_datav8.0=2026V0 ";
  command += "-j " + jsondir + " -d " + jsondir + "/payloads/pixelalignment_datav8.0=2026V0 ";
  command += "-i 9411";
  system(command.c_str());

  // -- summary
  command = "./bin/cdbSummaryGT -u " + jsondir + " -g mcidealv8.0V0 -d > mcidealv8.0V0.log";
  system(command.c_str());
  command = "./bin/cdbSummaryGT -u " + jsondir + " -g datav8.0=2026V0 -d > datav8.0=2026V0.log";
  system(command.c_str());
  command = "./bin/cdbSummaryGT -u " + jsondir + " -g mcrealisticv8.0=2026V0 -d > mcrealisticv8.0=2026V0.log";
  system(command.c_str());

  // -- recommendation how to proceed
  cout << "now you need to do (make sure DBHOST is set to localhost initially)" << endl;
  cout << "./bin/syncMongo --dir " + jsondir + " --host $DBHOST --sync gt --name datav8.0=2026V0 --deep " << endl;
  cout << "./bin/syncMongo --dir " + jsondir + " --host $DBHOST --sync gt --name mcrealisticv8.0=2026V0 --deep " << endl;
  cout << "./bin/syncMongo --dir " + jsondir + " --host $DBHOST --sync gt --name mcidealv8.0V0 --deep " << endl;
}

// ----------------------------------------------------------------------
void exeV81(string jsondir, string /*ignore*/) {
  cout << "executing v8.1" << endl;
  string command = "./bin/cdbInitGT -g datav8.1=2026V0 -j " + jsondir;
  system(command.c_str());
  command = "./bin/cdbInitGT -g mcrealisticv8.1=2026V0 -j " + jsondir;
  system(command.c_str());
  command = "./bin/cdbInitGT -g mcidealv8.1V0 -j " + jsondir;
  system(command.c_str());

  // -- manually add DF's alignment payload XXXX FIXME XXXX
  command = "./bin/cdbRunPayloadWriter -m 2026 -c pixelalignment ";
  command += "-f ascii/alignment_test2026_v8.root ";
  command += "-a \"DF alignment from 2026/11/24 (alignment_test2026_v8.root)\" ";
  command += "-p " + jsondir + "/payloads ";
  command += "-t datav8.0=2026V0 -i 9411";
  system(command.c_str());

  // -- manually add corresponding IOV into tag
  command = "./bin/cdbInsertIovTag -t pixelalignment_datav8.0=2026V0 ";
  command += "-j " + jsondir + " -d " + jsondir + "/payloads/pixelalignment_datav8.0=2026V0 ";
  command += "-i 9411";
  system(command.c_str());

  // -- manually add cabling map payload correcting 2026 swap
  command = "./bin/cdbRunPayloadWriter -m cablingmap-2026swap -f ascii/cablingMap-ideal.json -p " + jsondir + "/payloads -t datav8.1=2026V0 -i 9411";
  system(command.c_str());

  // -- manually add corresponding IOV into tag
  command = "./bin/cdbInsertIovTag -t cablingmap_datav8.1=2026V0 ";
  command += "-j " + jsondir + " -d " + jsondir + "/payloads/cablingmap_datav8.1=2026V0 ";
  command += "-i 9411";
  system(command.c_str());

  // -- summary
  command = "./bin/cdbSummaryGT -u " + jsondir + " -g mcidealv8.0V0 -d > mcidealv8.0V0.log";
  system(command.c_str());
  command = "./bin/cdbSummaryGT -u " + jsondir + " -g datav8.0=2026V0 -d > datav8.0=2026V0.log";
  system(command.c_str());
  command = "./bin/cdbSummaryGT -u " + jsondir + " -g mcrealisticv8.0=2026V0 -d > mcrealisticv8.0=2026V0.log";
  system(command.c_str());

  // -- recommendation how to proceed
  cout << "now you need to do (make sure DBHOST is set to localhost initially)" << endl;
  cout << "./bin/syncMongo --dir " + jsondir + " --host $DBHOST --sync gt --name datav8.0=2026V0 --deep " << endl;
  cout << "./bin/syncMongo --dir " + jsondir + " --host $DBHOST --sync gt --name mcrealisticv8.0=2026V0 --deep " << endl;
  cout << "./bin/syncMongo --dir " + jsondir + " --host $DBHOST --sync gt --name mcidealv8.0V0 --deep " << endl;
}


// ----------------------------------------------------------------------
// -- This is for 2026 conditions
// -- perfect unswapped alignment initially, then swapped-back alignment by DF
// -- Magnet on/off as during the beamtime
void exeV90(string jsondir, string gtstub) {
  string dagt = "data" + gtstub + "=2026V0";
  string mrgt = "mcrealistic" + gtstub + "=2026V0";
  string migt = "mcideal" + gtstub + "V0";
  cout << "executing v9.0" << endl;
  string command = "./bin/cdbInitGT -g " + dagt + " -j " + jsondir;
  system(command.c_str());
  command = "./bin/cdbInitGT -g " + mrgt + " -j " + jsondir;
  system(command.c_str());
  command = "./bin/cdbInitGT -g " + migt + " -j " + jsondir;
  system(command.c_str());

  // -- manually add DF's alignment payload 
  command = "./bin/cdbRunPayloadWriter -m 2026 -c pixelalignment ";
  command += "-f ascii/alignment_test2026_v8_swapped_back.root ";
  command += "-a \"DF alignment from 2026/12/11 (alignment_test2026_v8_swapped_back.root)\" ";
  command += "-p " + jsondir + "/payloads ";
  command += "-t " + dagt + " -i 9411";
  system(command.c_str());

  // -- manually add corresponding IOV into tag
  command = "./bin/cdbInsertIovTag -t pixelalignment_" + dagt + " ";
  command += "-j " + jsondir + " ";
  command += "-i 9411";
  system(command.c_str());

  // -- manually add cabling map payload correcting 2026 swap
  command = "./bin/cdbRunPayloadWriter -m cablingmap-2026swap -f ascii/cablingMap-ideal.json " ;
  command += " -p " + jsondir + "/payloads ";
  command += " -t " + dagt + " -i 9411";
  system(command.c_str());

  // -- manually add corresponding IOV into tag
  command = "./bin/cdbInsertIovTag -t cablingmap_" + dagt + " ";
  command += "-j " + jsondir + " ";
  command += "-i 9411";
  system(command.c_str());

  // -- manually add payloads for magnet on/off 
  command = "./bin/cdbRunPayloadWriter -c detsetupv1 -f ascii/detector-detsetupv1-" + gtstub + "-MagnetOff.json ";
  command += " -p " + jsondir + "/payloads ";
  command += "-t " + dagt + " -i 9411 -a \"magnet off initially in area\"";
  system(command.c_str());

  command = "./bin/cdbRunPayloadWriter -c detsetupv1 -f ascii/detector-detsetupv1-" + gtstub + "-MagnetOn.json ";
  command += " -p " + jsondir + "/payloads ";
  command += "-t " + dagt + " -i 10695 -a \"magnet turned on in area\"";
  system(command.c_str());

  command = "./bin/cdbRunPayloadWriter -c detsetupv1 -f ascii/detector-detsetupv1-" + gtstub + "-MagnetOff.json ";
  command += " -p " + jsondir + "/payloads ";
  command += "-t " + dagt + " -i 11564 -a \"magnet off to counteract the rising temperature\"";
  system(command.c_str());

  command = "./bin/cdbRunPayloadWriter -c detsetupv1 -f ascii/detector-detsetupv1-" + gtstub + "-MagnetOn.json ";
  command += " -p " + jsondir + "/payloads ";
  command += "-t " + dagt + " -i 11800 -a \"magnet back on after ramping up in five steps\"";
  system(command.c_str());

  command = "./bin/cdbRunPayloadWriter -c detsetupv1 -f ascii/detector-detsetupv1-" + gtstub + "-MagnetOff.json ";
  command += " -p " + jsondir + "/payloads ";
  command += "-t " + dagt + " -i 23712 -a \"magnet rampdown because of end of beamtime\"";
  system(command.c_str());

  // -- manually add corresponding IOV into tag
  command = "./bin/cdbInsertIovTag -t detsetupv1_" + dagt + " ";
  command += "-j " + jsondir + " ";
  for (auto iov : {9411,10695,11564,11800,23712}) {
    string rcommand = command + " -i " + to_string(iov);
    system(rcommand.c_str());
  }

  // -- summary
  command = "./bin/cdbSummaryGT -u " + jsondir + " -g " + migt + " -d > " + migt + ".log";
  system(command.c_str());
  command = "./bin/cdbSummaryGT -u " + jsondir + " -g " + dagt + " -d > " + dagt + ".log";
  system(command.c_str());
  command = "./bin/cdbSummaryGT -u " + jsondir + " -g " + mrgt + " -d > " + mrgt + ".log";
  system(command.c_str());

  // -- recommendation how to proceed
  cout << "now you need to do (make sure DBHOST is set to localhost initially)" << endl;
  cout << "./bin/syncMongo --dir " + jsondir + " --host $DBHOST --sync gt --name " + dagt + " --deep " << endl;
  cout << "./bin/syncMongo --dir " + jsondir + " --host $DBHOST --sync gt --name " + mrgt + " --deep " << endl;
  cout << "./bin/syncMongo --dir " + jsondir + " --host $DBHOST --sync gt --name " + migt + " --deep " << endl;
}
