#include <iostream>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <vector>
#include <string.h>
#include <chrono>
#include <algorithm> // for std::lower_bound
#include <iomanip>

#include <fstream>

//#include "cdbUtil.hh" 
#include "Mu3eConditions.hh"
#include "calPixelAlignment.hh"
#include "calPixelQualityLMV2.hh"

#include "cdbJSON.hh"
#include "base64.hh"

#include <nlohmann/json.hpp>
using json = nlohmann::ordered_json;


#include "asicInfo.hh"
#include "util.hh"

#include "TCanvas.h"
#include "TStyle.h"
#include "TFile.h"
#include "TTree.h"
#include "TH2F.h"
#include "TMath.h"
#include "TKey.h"
#include "TROOT.h"
#include "TSystem.h"

using namespace std;

// ----------------------------------------------------------------------
// fillQualityPixels
// -----------------
// Determine DQM information for pixelqualitylmv2.
// Vertex chips are three links (A, B, C). Layer 3 is one link (M).
//
// Notes: 
// (0) Based on 2025 version
// (1) Dead/problematic links are determined based on average (per-link) hits
// (2) Dead/problematic columns are determined based on average (per-column) hits 
// (3) Noisy pixels are determined on hit counts being larger than 10*sigma of the median (per-pixel) hits. 
// (4) If more than 40 of the pixels in a column are noisy, the entire column is flagged as suspect.
//     On beam data, a pixel below the lower threshold (median - 10*sigma) is Suspect,
//     and a pixel with no hits is NoHits.
// (5) Since columns do not have a quality flag, both dead and suspect columns simply appear as "bad" columns
// 
// Examples:
// ---------
// cd mu3eanca/run2026
//    ./bin/fillQualityPixels -g datav9.0=2026V0 -t datav9.0=2026V0 -c "testing"
//    -j ~/data/mu3e/cdb/ -f ~/data/mu3e/run2026/mlzr/v11/023/dqm_histos_23752.root 
//    -d $CDB/payloads -r ~/data/mu3e/run2026/raw/023/run23752.mid.lz4.json
//
// Create _iov_1 payload:
// moor>./bin/fillQualityPixels -i datav6.3=2025V0 -g datav6.4=2025V0 -j ~/data/mu3e/cdb/ -p 4
// ----------------------------------------------------------------------

#define JSONDIR "/data/experiment/mu3e/cdb/"
#define CSVSCHEMA "#chipID,nlink[,qual],ncol[,icol,iqual],npix[,icol,irow,iqual],nrate[,lvdserrrate],ovflratio,linkMask,linkMatrix,VNTimerDel,VPTimerDel,VNDAC,VPFoll,VNComp,VNHB,VPComp2,VPPump,VNLVDSDel,VNLVDS,VNDcl,VPDcl,VNDelPreEmp,VPDelPreEmp,VNDelDcl,VPDelDcl,VNDelDclMux,VPDelDclMux,VNVCO,VPVCO,VNOutPix,VPLoadPix,VNBiasPix,BLResDig,VNPix2,VPDAC,VPComp1,VNDel,VNRegC,VNFollPix,VNFBPix,VNPix,ThRes,BLResPix,BiasBlock_on,Bandgap_on,SelFast,timerend,ckdivend,ckdivend2,vcal,BLPix,ThPix,ThHigh,ThLow,ThHigh2,ThLow2,Baseline,VDAC1,ref_Vss,nlink[,medianHits],nlink[,nPixNoHits] NB: nlink 3 = A,B,C; nlink 1 = M"
// ----------------------------------------------------------------------
struct pixhit {
  unsigned int ichip;
  int icol, irow;
  int tot;
  int status;
};


// A link above this LVDS error rate [Hz] is bad.
static const long long kLvdsBadHz = 1000;

// ----------------------------------------------------------------------
void parseMidasMetaData(string filename);
void printRunInfoMap();
void createPayload(string, calAbs *, string, string, string);
void chipIDSpecBook(int chipid, int &station, int &layer, int &phi, int &z);
bool determineBrokenLinks(TH2 *h, vector<int> &links, double &overflowRatio);
void writeV2Chip(ofstream &ofs, int chipID, const AsicInfo &ai,
                 const vector<int> &quals, double overflowRatio,
                 const vector<int> &columns, const vector<int> &pixels,
                 const vector<double> &medianHits, const vector<int> &nPixNoHits);
void determineLinkHitStats(TH2 *h, const vector<int> &links,
                           vector<double> &medianHits, vector<int> &nPixNoHits);
bool linkCoversColumn(const vector<int> &links, int ix);
void determineDeadColumns(TH2 *h, vector<int> &colums, vector<int> &links);
void determineNoisyPixels(TH2 *h, vector<int> &pixels, vector<int> &colums, vector<int> &links); // icol,irow,iqual


string DATADIR("/Users/ursl/data/mu3e/run2026/raw");
//string DATADIR("/data/experiment/mu3e/data/2026/raw");

// ----------------------------------------------------------------------
string getDataSubdir(int runnumber) {
  int block = runnumber / 1000;
  string blockdir = Form("%03d", block);
  return Form("%s/%s", DATADIR.c_str(), blockdir.c_str());
}

// ----------------------------------------------------------------------
// -- VALID chipIDs for layer 1 and layer 2
// -- without this, the payloads will have too many chips 
// ----------------------------------------------------------------------
vector<int> gChipIDs = {1,2,3,4,5,6,
          33, 34, 35, 36, 37, 38,
          65, 66, 67, 68, 69, 70,
          97, 98, 99, 100, 101, 102,
          129, 130, 131, 132, 133, 134,
          161, 162, 163, 164, 165, 166,
          193, 194, 195, 196, 197, 198,
          225, 226, 227, 228, 229, 230,
          // -- layer 2
          1025, 1026, 1027, 1028, 1029, 1030,
          1057, 1058, 1059, 1060, 1061, 1062,
          1089, 1090, 1091, 1092, 1093, 1094,
          1121, 1122, 1123, 1124, 1125, 1126,
          1153, 1154, 1155, 1156, 1157, 1158,
          1185, 1186, 1187, 1188, 1189, 1190,
          1217, 1218, 1219, 1220, 1221, 1222,
          1249, 1250, 1251, 1252, 1253, 1254,
          1281, 1282, 1283, 1284, 1285, 1286,
          1313, 1314, 1315, 1316, 1317, 1318,
          // -- layer 3 central station (cf. db0/cdb2/cdbPayloadWriter.cc)
          2055, 2056, 2057, 2058, 2059, 2060, 2061, 2062, 2063, 2064, 2065, 2066, 2067, 2068, 2069, 2070, 2071, 
          2087, 2088, 2089, 2090, 2091, 2092, 2093, 2094, 2095, 2096, 2097, 2098, 2099, 2100, 2101, 2102, 2103, 
          2119, 2120, 2121, 2122, 2123, 2124, 2125, 2126, 2127, 2128, 2129, 2130, 2131, 2132, 2133, 2134, 2135, 
          2151, 2152, 2153, 2154, 2155, 2156, 2157, 2158, 2159, 2160, 2161, 2162, 2163, 2164, 2165, 2166, 2167, 
          2183, 2184, 2185, 2186, 2187, 2188, 2189, 2190, 2191, 2192, 2193, 2194, 2195, 2196, 2197, 2198, 2199, 
          2215, 2216, 2217, 2218, 2219, 2220, 2221, 2222, 2223, 2224, 2225, 2226, 2227, 2228, 2229, 2230, 2231, 
          2247, 2248, 2249, 2250, 2251, 2252, 2253, 2254, 2255, 2256, 2257, 2258, 2259, 2260, 2261, 2262, 2263, 
          2279, 2280, 2281, 2282, 2283, 2284, 2285, 2286, 2287, 2288, 2289, 2290, 2291, 2292, 2293, 2294, 2295, 
          2311, 2312, 2313, 2314, 2315, 2316, 2317, 2318, 2319, 2320, 2321, 2322, 2323, 2324, 2325, 2326, 2327, 
          2343, 2344, 2345, 2346, 2347, 2348, 2349, 2350, 2351, 2352, 2353, 2354, 2355, 2356, 2357, 2358, 2359, 
          2375, 2376, 2377, 2378, 2379, 2380, 2381, 2382, 2383, 2384, 2385, 2386, 2387, 2388, 2389, 2390, 2391, 
          2407, 2408, 2409, 2410, 2411, 2412, 2413, 2414, 2415, 2416, 2417, 2418, 2419, 2420, 2421, 2422, 2423, 
          2439, 2440, 2441, 2442, 2443, 2444, 2445, 2446, 2447, 2448, 2449, 2450, 2451, 2452, 2453, 2454, 2455, 
          2471, 2472, 2473, 2474, 2475, 2476, 2477, 2478, 2479, 2480, 2481, 2482, 2483, 2484, 2485, 2486, 2487, 
          2503, 2504, 2505, 2506, 2507, 2508, 2509, 2510, 2511, 2512, 2513, 2514, 2515, 2516, 2517, 2518, 2519, 
          2535, 2536, 2537, 2538, 2539, 2540, 2541, 2542, 2543, 2544, 2545, 2546, 2547, 2548, 2549, 2550, 2551, 
          2567, 2568, 2569, 2570, 2571, 2572, 2573, 2574, 2575, 2576, 2577, 2578, 2579, 2580, 2581, 2582, 2583, 
          2599, 2600, 2601, 2602, 2603, 2604, 2605, 2606, 2607, 2608, 2609, 2610, 2611, 2612, 2613, 2614, 2615, 
          2631, 2632, 2633, 2634, 2635, 2636, 2637, 2638, 2639, 2640, 2641, 2642, 2643, 2644, 2645, 2646, 2647, 
          2663, 2664, 2665, 2666, 2667, 2668, 2669, 2670, 2671, 2672, 2673, 2674, 2675, 2676, 2677, 2678, 2679, 
          2695, 2696, 2697, 2698, 2699, 2700, 2701, 2702, 2703, 2704, 2705, 2706, 2707, 2708, 2709, 2710, 2711, 
          2727, 2728, 2729, 2730, 2731, 2732, 2733, 2734, 2735, 2736, 2737, 2738, 2739, 2740, 2741, 2742, 2743, 
          2759, 2760, 2761, 2762, 2763, 2764, 2765, 2766, 2767, 2768, 2769, 2770, 2771, 2772, 2773, 2774, 2775, 
          2791, 2792, 2793, 2794, 2795, 2796, 2797, 2798, 2799, 2800, 2801, 2802, 2803, 2804, 2805, 2806, 2807
};

map<int, AsicInfo> gRunInfoMap;
bool gIsBeam(true);

// ----------------------------------------------------------------------
int main(int argc, char* argv[]) {

  // -- filter on US only?
  bool filterUS(true);

  // -- chipIDs that are in fact turned on (complete vertex)
  vector<pair<int, int> > vLayLdrTurnedOn = {
    {1, 1}, {1, 2}, {1, 3}, {1, 4}, {1, 5}, {1, 6}, {1, 7}, {1, 8},
    {2, 1}, {2, 2}, {2, 3}, {2, 4}, {2, 5}, {2, 6}, {2, 7}, {2, 8}, {2, 9}, {2, 10}
  };
 
  // -- command line arguments
  int verbose(0), mode(1), printMode(0);
  // note: mode = 1 PixelQuality, 2 PixelQualityV, 3 PixelQualityM
  string jsondir(JSONDIR), filename("nada.root");
  string tag("datav6.3=2025V0");
  string igt("datav6.2=2025Beam");
  string outputdir("/data/experiment/mu3e/data/prod/prompt/cdb");
  string rootMetaMidasFilename("/Users/ursl/data/mu3e/run2026/raw/023/run23752.mid.lz4.json");
  string comment("no comment provided :-(");

  for (int i = 0; i < argc; i++) {
    if (!strcmp(argv[i], "-c"))      {comment = argv[++i];}
    if (!strcmp(argv[i], "-d"))      {outputdir = argv[++i];}
    if (!strcmp(argv[i], "-f"))      {filename = argv[++i];}
    if (!strcmp(argv[i], "-t"))      {tag = argv[++i];}
    if (!strcmp(argv[i], "-g"))      {igt = argv[++i];}
    if (!strcmp(argv[i], "-j"))      {jsondir = argv[++i];}
    if (!strcmp(argv[i], "-m"))      {mode = atoi(argv[++i]);}
    if (!strcmp(argv[i], "-p"))      {printMode = atoi(argv[++i]);}
    if (!strcmp(argv[i], "-r"))      {rootMetaMidasFilename = argv[++i];}
    if (!strcmp(argv[i], "-v"))      {verbose = atoi(argv[++i]);}
  }
  

  parseMidasMetaData(rootMetaMidasFilename);
  printRunInfoMap();

  cout << "printMode = " << printMode << endl;

  // -- this is just to get the list of all chipIDs
  cdbAbs *pDB = new cdbJSON(jsondir, verbose);
  Mu3eConditions* pDC = Mu3eConditions::instance(igt, pDB);
  pDC->setRunNumber(1);
  if(!pDC->getDB()) {
      std::cout << "CDB database not found" << std::endl;
  }

  if (1 <= printMode && printMode <= 3) {
    cout << "print chipIDs printMode = " << printMode << endl;
    int station(0), layer(0), phi(0), z(0);
    calAbs* cal = pDC->getCalibration("pixelalignment_");
    calPixelAlignment* cpa = dynamic_cast<calPixelAlignment*>(cal);
    uint32_t i = 0;
    cpa->resetIterator();
    while(cpa->getNextID(i)) {
      uint32_t chipID = cpa->id(i);
      chipIDSpecBook(chipID, station, layer, phi, z);
      if (printMode == 1 && (layer < 3)) {
        // -- print all chipIDs
        cout << "chipID = " << cpa->id(i) << endl;
      } else if (printMode == 2 && (layer < 3) && (z < 4)) {
        // -- print US chipIDs
        cout << "chipID = " << cpa->id(i) <<  endl;
      } else if (printMode == 3 && (layer< 3) && (z > 3)) {
        // -- print DS chipIDs
        cout << "chipID = " << cpa->id(i) << endl;

      }

    }
  }
  if (4 == printMode) {
    int station(0), layer(0), phi(0), z(0);

    // -- create turned on CSV for all chipIDs
    ofstream ofs;
    string filename = Form("csv/deadlinks-allpixels.csv");
    ofs.open(filename);
    ofs << CSVSCHEMA << " NB: " << calPixelQualityLMV2::getStatusDocumentation() << endl;
    
    cout << "print all chipIDs" << endl;
    calAbs* cal = pDC->getCalibration("pixelalignment_");
    calPixelAlignment* cpa = dynamic_cast<calPixelAlignment*>(cal);
    uint32_t i = 0;
    cpa->resetIterator();
    while(cpa->getNextID(i)) {
      uint32_t chipID = cpa->id(i);
      chipIDSpecBook(chipID, station, layer, phi, z);
      if (layer < 3) {
        cout << "chipID = " << cpa->id(i) << " station/layer/phi/z = " << station << "/" << layer << "/" << phi << "/" << z << endl;
        AsicInfo ideal;
        ideal.linkMask = "111";
        ideal.linkMatrix = "ABC";
        ideal.ckdivend = 31;
        vector<int> quals = {0, 0, 0};
        vector<int> none;
        vector<double> medianHits = {0., 0., 0.};
        vector<int> nPixNoHits = {0, 0, 0};
        writeV2Chip(ofs, cpa->id(i), ideal, quals, 0., none, none, medianHits, nPixNoHits);
      }
    }  
    ofs.close();

    string hash = string("tag_pixelqualitylmv2_") + tag + string("_iov_1");
    calPixelQualityLMV2 *cpq = new calPixelQualityLMV2();
    cpq->readCsv(Form("csv/deadlinks-allpixels.csv"));
    string blob = cpq->makeBLOB();
    string schema = cpq->getSchema();
    string payloadcomment = comment + " " +  calPixelQualityLMV2::getStatusDocumentation();
    cout << "XXXXXXXXX createPayload with hash = " << hash << " comment = " << payloadcomment << " schema = " << schema << endl;
    createPayload(hash, cpq, "./payloads", schema, payloadcomment);
  
    return 0; 
  }


  vector<uint32_t> allSensorIDs;
  allSensorIDs.reserve(3000);
  calAbs* cal = pDC->getCalibration("pixelalignment_");
  calPixelAlignment* cpa = dynamic_cast<calPixelAlignment*>(cal);
  uint32_t i = 0;
  cpa->resetIterator();
  while(cpa->getNextID(i)) {
      allSensorIDs.push_back(cpa->id(i));
  }
  
  int run(-1);
  string sbla(filename);
  cout << "filename ->" << filename << "<-" << endl;
  if (string::npos != filename.find_last_of("/")) {
    string dir = filename.substr(0, filename.find_last_of("/")+1);
    cout << "dir ->" << dir << "<-" << endl;
    (sbla, dir, "");
  }
  // -- extract the runnumber and runclass
  replaceAll(sbla, ".root", "");
  size_t rIdx = sbla.rfind("_")+1;
  sbla = sbla.substr(rIdx);
  cout << "sbla ->" << sbla << "<-" << endl;  
  run = ::stoi(sbla);
  pDC->setRunNumber(run);
  runRecord rr = pDC->getRunRecord(run);
  rr.print();
  string runclass = rr.fBORRunClass;
  cout << "runclass = " << runclass << endl;
  if (rr.fEORComments.find("not found") != string::npos) {
    cout << "XXXXXXXXX runcomment not found" << endl;
    gIsBeam = false;
  } else {
    int qVertex = rr.fvDQ[rr.fDataQualityIdx].vertex;
    cout << "run = " << run << " runclass = " << runclass << " qVertex = " << qVertex << endl;
    if (runclass.find("Cosmic") != string::npos) {
      gIsBeam = false;
    }
    if (runclass.find("Calibration") != string::npos) {
      gIsBeam = false;
    }
    if (runclass.find("Test") != string::npos) {
      gIsBeam = false;
    }
  }
  cout << "gIsBeam = " << gIsBeam << endl;

  // ------------------------------------------------------------------
  cout << "gRunInfoMap.size() = " << gRunInfoMap.size() << endl;
  for (auto it : gRunInfoMap) {
    cout  << " globalChipID = " << it.first << " globalId = " << it.second.globalId 
      << " linkMask = " << it.second.linkMask[0] << it.second.linkMask[1] << it.second.linkMask[2]
      << " linkMatrix = " << it.second.linkMatrix[0] << it.second.linkMatrix[1] << it.second.linkMatrix[2]
      << " abcLinkMask = " << it.second.abcLinkMask[0] << it.second.abcLinkMask[1] << it.second.abcLinkMask[2]
      << " abcLinkMatrix = " << it.second.abcLinkMatrix[0] << it.second.abcLinkMatrix[1] << it.second.abcLinkMatrix[2]
      << " abcLinkErrs = " << it.second.abcLinkErrs[0] << ","<< it.second.abcLinkErrs[1] << "," << it.second.abcLinkErrs[2]
      << " ckdivend = " << it.second.ckdivend << " ckdivend2 = " << it.second.ckdivend2
      << endl;
  }
  
  // ckdivend2 when the MIDAS JSON did not carry one.
  int ckdivend2Default = (run < 3098) ? 15 : 31;

  string hash = string("tag_pixelqualitylmv2_") + tag + string("_iov_") + to_string(run);
  
  cout << "hallo" << endl;
  TFile *f = TFile::Open(filename.c_str());
  if (f) {
    if (!f->IsOpen()) {
      cout << "XXXXXXXXX pixelFillQualityLMV2 failed to open file " << filename << endl;
      return 0;
    }
  } else {
    cout  << "XXXXXXXXX pixelFillQualityLMV2 not found file " << filename << endl;
    return 0;
  }

  // -- read in ALL chipids in VTX
  vector<unsigned int> vchipid;
  vector<string> vStations = {"station_0"};
  map<string, int> vLayers  = {{"layer_1", 8}, {"layer_2", 10}, {"layer_3", 24}};
  map<int, TH2*> mHitmaps;

  // -- read in all hitmaps
  for (auto itS : vStations) {
    for (auto itL : vLayers) {
      for (int iLdr = 1; iLdr <= itL.second; ++iLdr) {
        stringstream ss;
        ss << "pixel/hitmaps/" << itS << "/" << itL.first
           << Form("/ladder_%02d", iLdr);
        string s = ss.str();
        if (0) cout << "TDirectory " << s << "<-" << endl;
        f->cd(s.c_str());
        TIter next(gDirectory->GetListOfKeys());
        TKey *key(0);
        while ((key = (TKey *)next())) {
          if (key) {
            if (0) cout << "found key " << s << endl;
            if (gROOT->GetClass(key->GetClassName())->InheritsFrom("TDirectory")) continue;
            if (!gROOT->GetClass(key->GetClassName())->InheritsFrom("TH1")) continue;       
            string name = key->GetName();
            string oname = s + "/" + name;
            if (string::npos != name.find("hitmap_perChip_withToTCut_")) continue;
            if (string::npos != name.find("hitmap_perChip")) {
              unsigned int chipID;
              replaceAll(name, "hitmap_perChip_", "");
              if (1) cout << "   .. chipID = ";
              chipID = ::stoi(name); 
              cout << chipID << " from name = " << oname << endl;
              if (0 == chipID) {
                cout << "  XXXXXXXXX  skipping illegal chipID = " << chipID << " from name = " << name << " is 0, skipping" << endl;
                continue;
              }
              vchipid.push_back(chipID);
              TH2F *h = (TH2F*)key->ReadObj();
              mHitmaps.insert(make_pair(chipID, h));
            }
          }
        }
      }
    }
  }

  cout << "mHitmaps.size() = " << mHitmaps.size() << endl;

  // -- do analysis
  vector<int> deadlinks, deadcolumns, noisyPixels;
  vector<double> medianHits;
  vector<int> nPixNoHits;
  if (gSystem->AccessPathName("csv")) {
    if (gSystem->mkdir("csv") != 0) {
      cout << "ERROR: cannot create directory csv" << endl;
    }
  }
  ofstream ofs;
  string csvname = Form("csv/pixelqualitylmv2-run%d.csv", run);
  ofs.open(csvname);
  ofs << CSVSCHEMA << " NB: " << calPixelQualityLMV2::getStatusDocumentation() << endl;
  for (auto it: mHitmaps){
    // -- debug with first 12 only FIXME
    //if (it.first != 1315) continue;
    // -- check if chipID is in the list of valid chipIDs
    if (find(gChipIDs.begin(), gChipIDs.end(), it.first) == gChipIDs.end()) {
      cout << "XXXXXXXXXchipID = " << it.first << " is not in the list of valid chipIDs" << endl;
      continue;
    }
    // -- clear all vectors for this new chipID
    deadlinks.clear();
    deadcolumns.clear();
    noisyPixels.clear();
    medianHits.clear();
    nPixNoHits.clear();
    // -- determine broken links
    if (verbose > 0) cout << "mHitmaps[" << it.first << "] : " << mHitmaps[it.first]->GetName() << endl;
    double overflowRatio = 0.;
    bool turnedOn = determineBrokenLinks(mHitmaps[it.first], deadlinks, overflowRatio);
    if (verbose > 0) cout << "chipID = " << it.first << " turnedOn = " << turnedOn
                          << " nlink = " << deadlinks.size() << endl;
    // -- determine dead columns
    if (gIsBeam) {
      determineDeadColumns(mHitmaps[it.first], deadcolumns, deadlinks);
    } else {
      deadcolumns.clear();
    }
   
    // -- determine noisy pixels
    determineNoisyPixels(mHitmaps[it.first], noisyPixels, deadcolumns, deadlinks);
    determineLinkHitStats(mHitmaps[it.first], deadlinks, medianHits, nPixNoHits);

    AsicInfo ai;
    auto iinfo = gRunInfoMap.find(static_cast<int>(it.first));
    if (iinfo != gRunInfoMap.end()) ai = iinfo->second;
    if (ai.ckdivend2 == 0) ai.ckdivend2 = ckdivend2Default;
    writeV2Chip(ofs, static_cast<int>(it.first), ai, deadlinks, overflowRatio, deadcolumns, noisyPixels,
                medianHits, nPixNoHits);
  }
  ofs.close();

  cout << "READING CSV: " << csvname << endl;
  calPixelQualityLMV2 *cpq = new calPixelQualityLMV2();
  cpq->readCsv(csvname);
  string schema = cpq->getSchema();
  string payloadcomment = comment + " " +  calPixelQualityLMV2::getStatusDocumentation();
  cout << "pixelqualitylmv2 chips = " << cpq->getPayloadSize() << " hash = " << hash << endl;
  createPayload(hash, cpq, outputdir, schema, payloadcomment);

  if (0) {
    cout << "WRITING CSV for validation: " << Form("csv/validatepixelqualitylmv2-run%d.csv", run) << endl;
    cpq->writeCsv(Form("csv/validatepixelqualitylmv2-run%d.csv", run));
  }
  cout << "This is the end, my friend" << endl;
  return 0;
}

// ----------------------------------------------------------------------
void createPayload(string hash, calAbs *a, string dir, string schema, string comment) {

  string sblob = a->makeBLOB();
  payload pl;
  pl.fHash = hash;
  pl.fComment = comment;
  pl.fSchema = schema;
  pl.fBLOB = sblob;
  cout << "######################################################################" << endl;
  cout << "### createPayload" << endl;
  cout <<  pl.printString(false) << endl;
  a->printBLOB(sblob);
  cout << "######################################################################" << endl;
  a->writePayloadToFile(hash, dir, pl);
}

// ----------------------------------------------------------------------
void chipIDSpecBook(int chipid, int &station, int &layer, int &phi, int &z) {
  station = chipid/(0x1<<12);
  layer   = chipid/(0x1<<10) % 4 + 1;
  phi     = chipid/(0x1<<5) % (0x1<<5) + 1;
 
  int zp  = chipid % (0x1<<5);
 
  if (layer == 3) {
    z = zp - 7;
  } else if (layer == 4) {
    z = zp - 6;
  } else {
    z = zp;
  }

}

// ----------------------------------------------------------------------
// "MMM" is the triplicated single link stored by setSingleLink.
// "M" is the pixelqualitylmv2 linkMatrix for that same chip.
static bool isSingleLink(const AsicInfo& ai, int chipID) {
  const string& m = ai.linkMatrix;
  if (m == "M") return true;
  if (m.size() >= 3
      && m[m.size() - 1] == 'M'
      && m[m.size() - 2] == 'M'
      && m[m.size() - 3] == 'M') return true;
  if (!m.empty()) return false;
  int station(0), layer(0), phi(0), z(0);
  chipIDSpecBook(chipID, station, layer, phi, z);
  return layer >= 3;
}

// ----------------------------------------------------------------------
// A non-zero quality covers those columns, so they are not also dead columns.
// Size 1 is the layer-3 M link and covers the whole sensor.
bool linkCoversColumn(const vector<int> &links, int ix) {
  if (links.size() == 1) return links[0] > 0;
  if (links.size() >= 1 && links[0] > 0 && ix < 89) return true;
  if (links.size() >= 2 && links[1] > 0 && ix >= 89 && ix < 173) return true;
  if (links.size() >= 3 && links[2] > 0 && ix >= 173) return true;
  return false;
}

// ----------------------------------------------------------------------
// One pixelqualitylmv2 CSV row. nlink 3 is A,B,C. nlink 1 is M.
// ckdivend and ckdivend2 are DAC fields, after timerend.
void writeV2Chip(ofstream &ofs, int chipID, const AsicInfo &ai,
                 const vector<int> &quals, double overflowRatio,
                 const vector<int> &columns, const vector<int> &pixels,
                 const vector<double> &medianHits, const vector<int> &nPixNoHits) {
  const bool single = quals.size() == 1;
  string mask, matrix;
  vector<double> rates;
  if (single) {
    int m = ai.abcLinkMask[0];
    mask = string(1, (m >= 0 && m <= 9) ? static_cast<char>('0' + m) : '0');
    matrix = "M";
    rates.push_back(static_cast<double>(ai.abcLinkErrs[0]));
  } else {
    mask = ai.linkMask.empty() ? "0" : ai.linkMask;
    matrix = ai.linkMatrix.empty() ? "E" : ai.linkMatrix;
    for (char letter : {'A', 'B', 'C'}) {
      int idx = -1;
      if (ai.letterToIndex(letter, idx)) rates.push_back(static_cast<double>(ai.abcLinkErrs[idx]));
      else rates.push_back(0.);
    }
  }

  ofs << chipID << "," << quals.size();
  for (int q : quals) ofs << "," << q;

  int ncol = static_cast<int>(columns.size() / 2);
  ofs << "," << ncol;
  for (int i = 0; i < ncol; ++i) ofs << "," << columns[2 * i] << "," << columns[2 * i + 1];

  int npix = static_cast<int>(pixels.size() / 3);
  ofs << "," << npix;
  for (int i = 0; i < npix; ++i) {
    ofs << "," << pixels[3 * i] << "," << pixels[3 * i + 1] << "," << pixels[3 * i + 2];
  }

  ofs << setprecision(17);
  ofs << "," << rates.size();
  for (double r : rates) ofs << "," << r;
  ofs << "," << overflowRatio << "," << mask << "," << matrix;

  uint32_t dac[50] = {};
  // Order matches calPixelQualityLMV2::readCsv. Unset DACs stay 0.
  dac[1]  = static_cast<uint32_t>(ai.biasVPTimerDel);
  dac[8]  = static_cast<uint32_t>(ai.biasVNLVDSDel);
  dac[9]  = static_cast<uint32_t>(ai.biasVNLVDS);
  dac[10] = static_cast<uint32_t>(ai.biasVNDcl);
  dac[11] = static_cast<uint32_t>(ai.biasVPDcl);
  dac[20] = static_cast<uint32_t>(ai.biasVNOutPix);
  dac[25] = static_cast<uint32_t>(ai.biasVPDAC);
  dac[38] = static_cast<uint32_t>(ai.ckdivend);
  dac[39] = static_cast<uint32_t>(ai.ckdivend2);
  dac[41] = static_cast<uint32_t>(ai.vdacBLPix);
  dac[43] = static_cast<uint32_t>(ai.vdacThHigh);
  dac[44] = static_cast<uint32_t>(ai.vdacThLow);
  dac[47] = static_cast<uint32_t>(ai.vdacBaseline);
  for (int i = 0; i < 50; ++i) ofs << "," << dac[i];
  ofs << "," << medianHits.size();
  for (double hits : medianHits) ofs << "," << hits;
  ofs << "," << nPixNoHits.size();
  for (int n : nPixNoHits) ofs << "," << n;
  ofs << endl;
}

// ----------------------------------------------------------------------
// Per-link median of occupied-pixel hits, and pixels with no hits.
// Vertex A/B/C use columns 1-88, 89-172, 173-256. Layer 3 M uses the whole sensor.
void determineLinkHitStats(TH2 *h, const vector<int> &links,
                           vector<double> &medianHits, vector<int> &nPixNoHits) {
  medianHits.clear();
  nPixNoHits.clear();
  const int nlink = static_cast<int>(links.size());
  static const int kX1[3] = {1, 89, 173};
  static const int kX2[3] = {88, 172, 256};

  for (int ilink = 0; ilink < nlink; ++ilink) {
    int x1 = 1;
    int x2 = h->GetNbinsX();
    if (nlink == 3) {
      x1 = kX1[ilink];
      x2 = kX2[ilink];
    }
    vector<double> hitCounts;
    int nNoHits = 0;
    for (int ix = x1; ix <= x2; ++ix) {
      for (int iy = 1; iy <= 250; ++iy) {
        double nhits = h->GetBinContent(ix, iy);
        if (nhits > 0.) hitCounts.push_back(nhits);
        else ++nNoHits;
      }
    }
    double median = 0.;
    const int npix = static_cast<int>(hitCounts.size());
    if (npix > 0) {
      const int mid = npix / 2;
      nth_element(hitCounts.begin(), hitCounts.begin() + mid, hitCounts.end());
      median = hitCounts[mid];
      if ((npix % 2) == 0) {
        double lower = *max_element(hitCounts.begin(), hitCounts.begin() + mid);
        median = 0.5 * (lower + median);
      }
    }
    medianHits.push_back(median);
    nPixNoHits.push_back(nNoHits);
  }
}

// ----------------------------------------------------------------------
// Link quality from the hitmap and the MIDAS metadata.
// Vertex: three links A, B, C. Layer 3: one link M.
// overflowRatio is overflow/nhits, 0 when there is no overflow, 9.99e99 when overflow dominates.
bool determineBrokenLinks(TH2 *h, vector<int> &links, double &overflowRatio) {
  bool DBX(false);

  // -- the histogram still used to provide the chip name
  string schip = h->GetName();
  replaceAll(schip, "hitmap_perChip_", "");
  int chipID = ::stoi(schip);

  AsicInfo ai;
  auto iinfo = gRunInfoMap.find(chipID);
  if (iinfo != gRunInfoMap.end()) ai = iinfo->second;
  const bool single = isSingleLink(ai, chipID);

  overflowRatio = 0.;
  int iOverFlow = static_cast<int>(h->Integral(1, 256, 251, 252));
  double nhits = h->Integral(1, 256, 1, 250);
  if (iOverFlow > 0) {
    if (nhits <= 0. || iOverFlow > nhits) overflowRatio = 9.99e99;
    else overflowRatio = static_cast<double>(iOverFlow) / nhits;
  }

  const bool inMeta = (iinfo != gRunInfoMap.end());
  const int nlink = single ? 1 : 3;

  if (DBX) cout << "XXX chipID = " << chipID << " single = " << single
                << " inMeta = " << inMeta
                << " linkMask = " << ai.linkMask << " linkMatrix = " << ai.linkMatrix << endl;

  auto pushQual = [&](int q) {
    for (int i = 0; i < nlink; ++i) links.push_back(q);
  };

  // -- hand-curated list to avoid getting lost in algorithmic nightmares
  vector<int> vBadChips = {};
  if (find(vBadChips.begin(), vBadChips.end(), chipID) != vBadChips.end()) {
    pushQual(calPixelQualityLMV2::DeclaredBad);
    return false;
  }

  // Absent from the MIDAS file. Not the same as mask 0.
  if (!inMeta) {
    pushQual(calPixelQualityLMV2::NoMetadata);
    return false;
  }

  // Surviving status, highest first:
  //   unmasked + (rate > kLvdsBadHz or 'E') -> this link LVDSErrorLink,
  //     every other link LVDSErrorOtherLink, and those are left unchanged
  //   masked + (rate or 'E') -> LVDSErrorLink
  //   masked, no LVDS -> Masked
  //   unmasked, no LVDS, edge-mean pattern -> LVDSErrorTopBottomEdge
  //   no hits -> NoHits, otherwise Good
  // 'E' is a matrix letter that is not A, B, or C. letterToIndex fails for it.
  // A,B,C sit at right-hand slots 2,1,0 in a 3-character matrix.
  static const int kSlot[3] = {2, 1, 0};
  static const char kSensor[3] = {'A', 'B', 'C'};
  static const int kX1[3] = {1, 89, 173};
  static const int kX2[3] = {88, 172, 256};

  auto columnEdge = [&](int x1, int x2, double hits) {
    if (hits < 1) return false;
    TH1D *hmean = new TH1D("hmeanLink", "hmeanLink", 256, 0, 256);
    for (int ix = x1; ix <= x2; ++ix) {
      TH1D *py = h->ProjectionY("pyLink", ix, ix);
      if (py->GetSumOfWeights() > 0) hmean->Fill(py->GetMean());
      delete py;
    }
    bool edge = false;
    if (hmean->GetEntries() > 0) {
      double mean = hmean->GetMean();
      edge = (mean < 10 || mean > 245);
    }
    delete hmean;
    return edge;
  };

  bool isE[3] = {false, false, false};
  bool masked[3] = {false, false, false};
  bool unmasked[3] = {false, false, false};
  bool highRate[3] = {false, false, false};
  bool edge[3] = {false, false, false};
  double hits[3] = {0, 0, 0};

  if (single) {
    hits[0] = h->Integral(1, 256, 1, 250);
    isE[0] = (ai.abcLinkMatrix[0] == 'E');
    int mask = ai.abcLinkMask[0];
    masked[0] = (mask == 0);
    unmasked[0] = (mask == 1);
    highRate[0] = (ai.abcLinkErrs[0] > kLvdsBadHz);
    edge[0] = columnEdge(1, 256, hits[0]);
  } else {
    for (int i = 0; i < 3; ++i) {
      hits[i] = h->Integral(kX1[i], kX2[i], 1, 250);
      int idx = -1;
      if (ai.letterToIndex(kSensor[i], idx)) {
        isE[i] = false;
      } else {
        isE[i] = true;
        idx = kSlot[i];
      }
      int mask = ai.abcLinkMask[idx];
      masked[i] = (mask == 0);
      unmasked[i] = (mask == 1);
      highRate[i] = (ai.abcLinkErrs[idx] > kLvdsBadHz);
      edge[i] = columnEdge(kX1[i], kX2[i], hits[i]);
    }
  }

  int lkStatus[3] = {
    calPixelQualityLMV2::Good,
    calPixelQualityLMV2::Good,
    calPixelQualityLMV2::Good
  };
  bool frozen[3] = {false, false, false};
  bool ownUnmaskedLvds[3] = {false, false, false};
  bool anyUnmaskedLvds = false;
  for (int i = 0; i < nlink; ++i) {
    ownUnmaskedLvds[i] = unmasked[i] && (highRate[i] || isE[i]);
    if (ownUnmaskedLvds[i]) anyUnmaskedLvds = true;
  }
  for (int i = 0; i < nlink; ++i) {
    if (ownUnmaskedLvds[i]) {
      lkStatus[i] = calPixelQualityLMV2::LVDSErrorLink;
      frozen[i] = true;
    } else if (anyUnmaskedLvds) {
      lkStatus[i] = calPixelQualityLMV2::LVDSErrorOtherLink;
      frozen[i] = true;
    }
  }
  for (int i = 0; i < nlink; ++i) {
    if (frozen[i]) continue;
    if (masked[i] && (highRate[i] || isE[i])) {
      lkStatus[i] = calPixelQualityLMV2::LVDSErrorLink;
      frozen[i] = true;
    }
  }
  for (int i = 0; i < nlink; ++i) {
    if (frozen[i]) continue;
    if (masked[i]) {
      lkStatus[i] = calPixelQualityLMV2::Masked;
      frozen[i] = true;
    }
  }
  for (int i = 0; i < nlink; ++i) {
    if (frozen[i]) continue;
    if (unmasked[i] && edge[i]) {
      lkStatus[i] = calPixelQualityLMV2::LVDSErrorTopBottomEdge;
      frozen[i] = true;
    }
  }
  for (int i = 0; i < nlink; ++i) {
    if (frozen[i]) continue;
    lkStatus[i] = (hits[i] < 1) ? calPixelQualityLMV2::NoHits : calPixelQualityLMV2::Good;
  }

  if (DBX) {
    cout << "chipID = " << chipID;
    for (int i = 0; i < nlink; ++i) {
      cout << " [" << i << "]=" << lkStatus[i]
           << " E=" << isE[i] << " mask=" << masked[i]
           << " rate=" << highRate[i] << " hits=" << hits[i];
    }
    cout << endl;
  }

  for (int i = 0; i < nlink; ++i) links.push_back(lkStatus[i]);
  return true;
}


// ----------------------------------------------------------------------
void determineDeadColumns(TH2 *h, vector<int> &columns, vector<int> &links) {
  bool DBX(false);
  double minHits(1);
  double meanHits = h->Integral(1, 256, 1, 250)/h->GetNbinsX();
  if (meanHits < 10) {
    minHits = 0;
  } else {
    minHits = meanHits/10.;
    minHits = 1;
  }
  // -- the histogram still used to provide the chip name
  string schip = h->GetName();
  replaceAll(schip, "hitmap_perChip_", "");
  int chipID = ::stoi(schip);
 
  if (DBX) cout << "chipID = " << chipID << " meanHits = " << meanHits << " minHits = " << minHits << endl;
  // -- loop over bin indices, not column indices
  for (int ix = 1; ix <= h->GetNbinsX(); ++ix) {
    double nHits = h->Integral(ix, ix, 1, 250);

    if (nHits < minHits) {
      // -- already accounted for by a bad A/B/C link, or by the one M link
      if (linkCoversColumn(links, ix)) {
        continue;
      }
      columns.push_back(ix-1);
      columns.push_back(8); 
      if (DBX) {
        cout << "determineDeadColumns> ix = " << ix << " pushed! nHits = " << nHits
             << " minHits = " << minHits << " deadlinks = ";
        for (auto itL : links) {
          cout << itL << " ";
        }
        cout << endl; 
      }

    }
  }

}

// ----------------------------------------------------------------------
void determineNoisyPixels(TH2 *h, vector<int> &noisyPixels, vector<int> &columns, vector<int> &links) {
  bool DBX(false);
  // columns is (column, status) pairs. Match the column, not a status value.
  auto columnListed = [](const vector<int>& cols, int col) {
    for (size_t i = 0; i + 1 < cols.size(); i += 2) {
      if (cols[i] == col) return true;
    }
    return false;
  };

  // -- the histogram still used to provide the chip name
  string schip = h->GetName();
  replaceAll(schip, "hitmap_perChip_", "");
  int chipID = ::stoi(schip);

  // -- Occupied pixels only. Empty pixels would put the median at zero on a sparse chip.
  vector<double> hitCounts;
  for (int ix = 1; ix <= h->GetNbinsX(); ++ix) {
    for (int iy = 1; iy <= h->GetNbinsY(); ++iy) {
      double nhits = h->GetBinContent(ix, iy);
      if (nhits > 0.) hitCounts.push_back(nhits);
    }
  }
  const int npix = static_cast<int>(hitCounts.size());
  if (DBX) cout << "chipID = " << h->GetName() << " npix = " << npix << endl;
  if (npix > 0) {
    // -- noise threshold is 10 x sigma above the median hit number per occupied pixel
    double NSIGMA(10.0);
    // -- if more than SUSPECTMAXIMUM pixels in a column are noisy, flag the entire column as suspect
    double SUSPECTMAXIMUM(40);
    const int mid = npix / 2;
    nth_element(hitCounts.begin(), hitCounts.begin() + mid, hitCounts.end());
    double medianHits = hitCounts[mid];
    if ((npix % 2) == 0) {
      double lower = *max_element(hitCounts.begin(), hitCounts.begin() + mid);
      medianHits = 0.5 * (lower + medianHits);
    }
    // Poisson width of that median. The median is not pulled up by the noisy tail.
    double medianHitsE = TMath::Sqrt(medianHits);
    double noiseThr  = medianHits + NSIGMA*medianHitsE;
    double noiseThr2  = medianHits - NSIGMA*medianHitsE;
    if (noiseThr2 < 0.) noiseThr2 = 1.;
    if (medianHits > 0.) {
      if (DBX) cout << "medianHits = " << medianHits << " +/- " << medianHitsE
                    << " noise threshold = " << noiseThr << endl;
    }
    int nNoisyPix(0);
    int nNoHits(0);
    int nSuspect(0);
    int colNoisyPixels(0);
    for (int ix = 1; ix <= h->GetNbinsX(); ++ix) {
      colNoisyPixels = 0;
      // -- skip columns covered by a bad link (three vertex links, or one M link)
      if (linkCoversColumn(links, ix)) {
        continue;
      }
      for (int iy = 1; iy <= h->GetNbinsY(); ++iy) {

        double nhits = h->GetBinContent(ix,iy);
        if (nhits > noiseThr) {
          if (DBX) cout << "chipID = " << chipID << " noisy pixel at icol/irow = " << ix-1 << "/" << iy-1  << " nhits = " << nhits << " noiseThr = " << noiseThr << endl;
          ++nNoisyPix;
          ++colNoisyPixels;
          noisyPixels.push_back(ix-1);
          noisyPixels.push_back(iy-1);
          noisyPixels.push_back(1);  
          if (DBX) {
            cout << "  noisy pixel at icol/irow = " << ix-1 << "/" << iy-1  << " nhits = " << nhits << endl;
          }
        }
      }
      if (DBX) cout << "col = " << ix-1 << "  colNoisyPixels = " << colNoisyPixels << " SUSPECTMAXIMUM = " << SUSPECTMAXIMUM << endl;
      if (colNoisyPixels > SUSPECTMAXIMUM) {
        for (int i = 0; i < colNoisyPixels; ++i) {
          // -- remove the noisy pixel col,row,iqual
          noisyPixels.pop_back(); 
          noisyPixels.pop_back();
          noisyPixels.pop_back();
        }

        // -- possibly out of order!
        columns.push_back(ix-1);
        columns.push_back(2);

        if (DBX) {
          cout << "  -> colNoisyPixels > SUSPECTMAXIMUM -> removing " << colNoisyPixels << " noisy pixels, deadcolumn: " << endl;
          for (auto it00: columns) {
            cout << it00 << " ";
          }
          cout << endl;
        }
      }

      // A listed column is already dead or suspect. Low pixels are beam-only,
      // and they are stored after the noisy-column removal so that removal
      // only drops the noisy pixels of this column.
      // ------------------------------------------------------------------------------
      // This was added in 2025-09-15 to catch low pixels on beam-only chips.
      // It is disabled for 2026-12-22 because it blows up too much the payload size!
      // ------------------------------------------------------------------------------
      if (0 && gIsBeam && !columnListed(columns, ix - 1)) {
        for (int iy = 1; iy <= h->GetNbinsY(); ++iy) {
          double nhits = h->GetBinContent(ix, iy);
          int qual = -1;
          if (nhits < 1.) qual = calPixelQualityLMV2::NoHits;
          else if (nhits < noiseThr2) qual = calPixelQualityLMV2::Suspect;
          if (qual < 0) continue;
          if (qual == calPixelQualityLMV2::NoHits) ++nNoHits;
          else ++nSuspect;
          noisyPixels.push_back(ix - 1);
          noisyPixels.push_back(iy - 1);
          noisyPixels.push_back(qual);
          if (DBX) {
            cout << "  low pixel at icol/irow = " << ix - 1 << "/" << iy - 1
                 << " nhits = " << nhits << " qual = " << qual << endl;
          }
        }
      }

    }
    if (DBX) cout << "  -> nNoisyPixel = " << nNoisyPix
                  << " nNoHits = " << nNoHits
                  << " nSuspect = " << nSuspect << endl;
  }
}


// ----------------------------------------------------------------------
static bool fileExists(const string& filename) {
  ifstream in(filename.c_str());
  return in.good();
}

// ----------------------------------------------------------------------
// Section names such as "L1 US 1-4" and "L2 DS 8-10".
// "Central US Layer 3" does not match; that is a one-link section.
static bool isL12Section(const string& name) {
  return name.find("L1") != string::npos
      || name.find("L2") != string::npos;
}

static bool isLayer3Section(const string& name) {
  return name.find("Layer 3") != string::npos;
}

// ----------------------------------------------------------------------
// The JSON stores linkMask, linkMatrix and lvdsErrRates left to right.
// abcLink*[link] and lvdsErrRate* are filled in right-hand order:
// link 0 is the rightmost entry. Which sensor that is comes from
// AsicInfo::letterToIndex / indexToLetter, not from the slot number.
// abcLinkMatrix holds the letter itself: 'A', 'B', 'C', 'E', or 'M'.
static void decodeLinksRhs(AsicInfo& ai, const vector<long long>& rates) {
  const int n = 3;
  for (int link = 0; link < n; ++link) {
    int src = n - 1 - link;
    ai.abcLinkMask[link] = 0;
    ai.abcLinkErrs[link] = (src < (int)rates.size() ? rates[src] : 0);
    ai.abcLinkMatrix[link] = 'E';
    ai.abcLinkNames[link] = "E";
    ai.abcLinkOffsets[link] = link;
    if ((int)ai.linkMask.size() > src) {
      char c = ai.linkMask[src];
      if (c >= '0' && c <= '9') ai.abcLinkMask[link] = c - '0';
    }
    if ((int)ai.linkMatrix.size() > src) {
      char c = ai.linkMatrix[src];
      ai.abcLinkNames[link] = string(1, c);
      if (c == 'E' || c == 'M' || (c >= 'A' && c <= 'C')) ai.abcLinkMatrix[link] = c;
    }
  }
  ai.lvdsErrRate0 = ai.abcLinkErrs[0];
  ai.lvdsErrRate1 = ai.abcLinkErrs[1];
  ai.lvdsErrRate2 = ai.abcLinkErrs[2];
}

// ----------------------------------------------------------------------
static bool linkIsBad(const AsicInfo& ai, int link) {
  return ai.abcLinkMatrix[link] == 'E' || ai.abcLinkErrs[link] > kLvdsBadHz;
}

// ----------------------------------------------------------------------
// -- gRunInfoMap is a std::map, so iteration is in globalId order.
void printRunInfoMap() {
  cout << "gRunInfoMap " << gRunInfoMap.size() << " entries, sorted by globalId" << endl;
  bool badCase(false);
  for (const auto& it : gRunInfoMap) {
    const AsicInfo& ai = it.second;
    cout << "globalId=" << it.first
         << " " << ai.FEBName
         << " linkMatrix=" << ai.linkMatrix
         << " linkMask=" << ai.linkMask;
    for (int link = 0; link < 3; ++link) {
      char letter = '?';
      bool mapped = ai.indexToLetter(link, letter);
      bool bad = !mapped || linkIsBad(ai, link);
      cout << " | link" << link
           << " " << (mapped ? string(1, letter) : ai.abcLinkNames[link])
           << " mask=" << ai.abcLinkMask[link]
           << " rate=" << ai.abcLinkErrs[link]
           << (bad ? " BAD" : "");
    }
    for (char letter : {'A', 'B', 'C'}) {
      int idx = -1;
      if (ai.letterToIndex(letter, idx)) cout << " " << letter << "->link" << idx;
      else cout << " " << letter << "->?";
    }
    if (badCase) {
      cout << "BAD CASE" << endl;
    }
    cout << endl;
  }
}

// ----------------------------------------------------------------------
// One physical link reads out submatrices A, B, and C. The same mask,
// rate, and letter 'M' are stored in every slot.
static void setSingleLink(AsicInfo& ai, int mask, long long rate) {
  char digit = (mask >= 0 && mask <= 9) ? static_cast<char>('0' + mask) : '0';
  ai.linkMask = string(3, digit);
  ai.linkMatrix = "MMM";
  ai.lvdsErrRate0 = rate;
  ai.lvdsErrRate1 = rate;
  ai.lvdsErrRate2 = rate;
  for (int link = 0; link < 3; ++link) {
    ai.abcLinkMask[link] = mask;
    ai.abcLinkErrs[link] = rate;
    ai.abcLinkMatrix[link] = 'M';
    ai.abcLinkNames[link] = "M";
    ai.abcLinkOffsets[link] = link;
  }
}

// ----------------------------------------------------------------------
// dacs.bias / dacs.conf / dacs.vdac. Missing keys stay 0.
static int jsonDac(const json& obj, const char* key) {
  if (!obj.contains(key) || !obj[key].is_number()) return 0;
  return obj[key].get<int>();
}

static void readAsicDacs(AsicInfo& ai, const json& asic) {
  if (!asic.contains("dacs") || !asic["dacs"].is_object()) return;
  const json& dacs = asic["dacs"];
  if (dacs.contains("bias") && dacs["bias"].is_object()) {
    const json& b = dacs["bias"];
    ai.biasVNDcl = jsonDac(b, "VNDcl");
    ai.biasVNLVDS = jsonDac(b, "VNLVDS");
    ai.biasVNLVDSDel = jsonDac(b, "VNLVDSDel");
    ai.biasVNOutPix = jsonDac(b, "VNOutPix");
    ai.biasVPDAC = jsonDac(b, "VPDAC");
    ai.biasVPDcl = jsonDac(b, "VPDcl");
    ai.biasVPTimerDel = jsonDac(b, "VPTimerDel");
  }
  if (dacs.contains("conf") && dacs["conf"].is_object()) {
    const json& c = dacs["conf"];
    ai.ckdivend = jsonDac(c, "ckdivend");
    ai.ckdivend2 = jsonDac(c, "ckdivend2");
  }
  if (dacs.contains("vdac") && dacs["vdac"].is_object()) {
    const json& v = dacs["vdac"];
    ai.vdacBLPix = jsonDac(v, "BLPix");
    ai.vdacThHigh = jsonDac(v, "ThHigh");
    ai.vdacThLow = jsonDac(v, "ThLow");
    ai.vdacBaseline = jsonDac(v, "Baseline");
  }
}

// ----------------------------------------------------------------------
void parseMidasMetaData(string filename) {
  if (!fileExists(filename)) {
    cout << "parseMidasMetaData> ERROR: file " << filename << " does not exist" << endl;
    return;
  }
  json j;
  ifstream f(filename);
  f >> j;
  if (!j.contains("febs") || !j["febs"].is_array()) {
    cout << "parseMidasMetaData> ERROR: no febs array in " << filename << endl;
    return;
  }

  gRunInfoMap.clear();
  int nAsic = 0;
  int nBad = 0;
  int nLayer3Skip = 0;
  for (const auto& section : j["febs"]) {
    if (!section.contains("name") || !section["name"].is_string()) continue;
    string secName = section["name"].get<string>();
    if (!section.contains("asics") || !section["asics"].is_array()) continue;

    if (isLayer3Section(secName)) {
      for (const auto& a : section["asics"]) {
        int gid = a.value("globalId", 0);
        if (gid <= 0) {
          ++nLayer3Skip;
          continue;
        }
        if (!a.contains("linkMask") || !a["linkMask"].is_string()) {
          cout << "parseMidasMetaData> WARNING: " << secName
               << " globalId=" << gid << " has no linkMask" << endl;
          continue;
        }
        AsicInfo ai;
        ai.FEBName = secName;
        ai.fedID = section.value("index", -1);
        ai.confId = a.value("confId", 0);
        ai.globalId = gid;
        ai.idxInSection = a.value("index", 0);
        ai.FEBLinkName = a.value("FEBLink", "");
        ai.linkMask = a.value("linkMask", "");
        readAsicDacs(ai, a);
        long long rate = 0;
        if (a.contains("lvdsErrRate") && a["lvdsErrRate"].is_number()) {
          rate = a["lvdsErrRate"].get<long long>();
        }
        int mask = 0;
        if (!ai.linkMask.empty() && ai.linkMask[0] >= '0' && ai.linkMask[0] <= '9') {
          mask = ai.linkMask[0] - '0';
        }
        setSingleLink(ai, mask, rate);
        bool bad = linkIsBad(ai, 0);
        if (bad) ++nBad;
        if (gRunInfoMap.count(ai.globalId)) {
          cout << "parseMidasMetaData> WARNING: duplicate globalId " << ai.globalId << endl;
        }
        gRunInfoMap[ai.globalId] = ai;
        ++nAsic;
      }
      continue;
    }

    if (!isL12Section(secName)) continue;

    for (const auto& a : section["asics"]) {
      if (!a.contains("linkMatrix") || !a["linkMatrix"].is_string()) continue;
      AsicInfo ai;
      ai.FEBName = secName;
      ai.fedID = section.value("index", -1);
      ai.confId = a.value("confId", 0);
      ai.globalId = a.value("globalId", 0);
      ai.FEBLinkName = a.value("FEBLink", "");
      ai.linkMask = a.value("linkMask", "");
      ai.linkMatrix = a.value("linkMatrix", "");
      readAsicDacs(ai, a);

      vector<long long> rates(3, 0);
      if (a.contains("lvdsErrRates") && a["lvdsErrRates"].is_array()) {
        const auto& arr = a["lvdsErrRates"];
        for (size_t i = 0; i < arr.size() && i < rates.size(); ++i) {
          if (arr[i].is_number()) rates[i] = arr[i].get<long long>();
        }
      }
      decodeLinksRhs(ai, rates);

      if (gRunInfoMap.count(ai.globalId)) {
        cout << "parseMidasMetaData> WARNING: duplicate globalId " << ai.globalId << endl;
      }
      gRunInfoMap[ai.globalId] = ai;
      ++nAsic;
    }
  }
  if (nLayer3Skip) {
    cout << "parseMidasMetaData> Layer 3 skipped " << nLayer3Skip
         << " ASICs with no globalId" << endl;
  }
} 
