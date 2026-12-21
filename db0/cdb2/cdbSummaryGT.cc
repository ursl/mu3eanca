#include <iostream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <cstring>

#include "cdbJSON.hh"
#include "cdbRest.hh"
#include "calCablingMap.hh"
#include "calDetSetupV1.hh"
#include "calEventStuffV1.hh"
#include "calEventStuffV3.hh"
#include "calFibreAlignment.hh"
#include "calFibreQuality.hh"
#include "calFibreQualityV2.hh"
#include "calMppcAlignment.hh"
#include "calPixelAlignment.hh"
#include "calPixelEfficiency.hh"
#include "calPixelMask.hh"
#include "calPixelQualityLMV2.hh"
#include "calPixelTimeCalibration.hh"
#include "calTileAlignment.hh"
#include "calTileQuality.hh"
#include "calTileTimeCalibration.hh"

using namespace std;

// ----------------------------------------------------------------------
// cdbSummaryGT
// ------------
// Summarize a global tag: name, number of tags, comment, and per-tag:
// tag name, IOV length, comment.
//
// Usage: ./cdbSummaryGT -u <URI> -g <GT>
//    or: ./cdbSummaryGT -u <URI> -t <tag>
//
//   -d          dump the payload(s) contained in 
//   -g, --gt    Global tag name (required unless -t is used)
//   -n          Do NOT read all payloads of a tag
//   -p, --pat   Pattern to match GT names, when no -g or -t is used (summary for all GTs matching pattern)
//   -t, --tag   List all global tags whose tag list contains <tag> (exact match)
//   -u, --uri   CDB URI: path for cdbJSON, or http(s) URL for cdbRest
//
// ----------------------------------------------------------------------

void printUsage(const char* progname) {
  cout << "Usage: " << progname << " -u <URI> (-g <GT> | -t <tag> | -p <pattern>)" << endl;
  cout << "  -d          dump the payload(s) contained in the GT" << endl;
  cout << "  -g, --gt    Global tag name (summary for one GT)" << endl;
  cout << "  -n          Do NOT read all payloads of a tag" << endl;
  cout << "  -p, --pat   Pattern to match GT names, when no -g or -t is used (summary for all GTs matching pattern)" << endl;
  cout << "  -t, --tag   List GT names + comments that include this tag (exact)" << endl;
  cout << "  -u, --uri   CDB URI (path for JSON, http URL for REST)" << endl;
  cout << endl;
  cout << "Examples:" << endl;
  cout << "  cdbSummaryGT -u http://mu3edb0/cdb" << endl;
  cout << "  cdbSummaryGT -u http://127.0.0.1:5050/cdb (only if you know what you are doing on localhost)" << endl;
  cout << "  cdbSummaryGT -u /data/project/mu3e/cdb/ -g datav6.5=2025V0" << endl;
  cout << "  cdbSummaryGT -u /data/project/mu3e/cdb/ -t pixelqualitylm_datav6.5=2025V0" << endl;
  cout << "  cdbSummaryGT -u /data/project/mu3e/cdb/ -p mcrealistic" << endl;
  cout << endl;
}

// ----------------------------------------------------------------------
// Wrap text at ~width chars, breaking at space when possible.
// Returns string with newlines; continuation lines are prefixed with indent.
string wrapComment(const string& text, size_t width = 60, const string& indent = "             ") {
  if (text.empty()) return "";
  string result;
  size_t pos = 0;
  bool first = true;
  while (pos < text.size()) {
    size_t chunk = (pos + width < text.size()) ? width : text.size() - pos;
    size_t breakPos = pos + chunk;
    if (breakPos < text.size()) {
      size_t lastSpace = text.rfind(' ', breakPos);
      if (lastSpace != string::npos && lastSpace > pos) breakPos = lastSpace + 1;
    }
    if (!first) result += indent;
    result += text.substr(pos, breakPos - pos);
    if (breakPos < text.size()) result += "\n";
    pos = breakPos;
    while (pos < text.size() && text[pos] == ' ') pos++;
    first = false;
  }
  return result;
}

// ----------------------------------------------------------------------
calAbs* getCalClass(string tag, cdbAbs* pDB) {
  calAbs* cal = nullptr;
  if (tag.find("cablingmap") == 0) cal = new calCablingMap(pDB);
  else if (tag.find("detconfv1") == 0) {
    cout << "ERROR: detconfv1 is deprecated. Use detsetupv1 instead" << endl;
    return nullptr;
  } else if (tag.find("detsetupv1") == 0) cal = new calDetSetupV1(pDB);
  else if (tag.find("eventstuffv1") == 0) cal = new calEventStuffV1(pDB);
  else if (tag.find("eventstuffv3") == 0) cal = new calEventStuffV3(pDB);
  else if (tag.find("eventstuffv2") == 0) cal = new calEventStuffV3(pDB);
  else if (tag.find("fibrealignment") == 0) cal = new calFibreAlignment(pDB);
  else if (tag.find("fibrequalityv2_") == 0) cal = new calFibreQualityV2(pDB);
  else if (tag.find("fibrequality_") == 0) cal = new calFibreQualityV2(pDB);
  else if (tag.find("mppcalignment") == 0) cal = new calMppcAlignment(pDB);
  else if (tag.find("pixelalignment") == 0) cal = new calPixelAlignment(pDB);
  else if (tag.find("pixelqualitylmv2_") == 0) cal = new calPixelQualityLMV2(pDB);
  else if (tag.find("pixelqualitylm_") == 0) cal = new calPixelQualityLMV2(pDB);
  else if (tag.find("pixelefficiency") == 0) cal = new calPixelEfficiency(pDB);
  else if (tag.find("pixelmask") == 0) cal = new calPixelMask(pDB); 
  else if (tag.find("pixeltimecalibration") == 0) cal = new calPixelTimeCalibration(pDB);
  else if (tag.find("tilealignment") == 0) cal = new calTileAlignment(pDB);
  else if (tag.find("tilequality") == 0) cal = new calTileQuality(pDB);
  else if (tag.find("tiletimecalibration") == 0) cal = new calTileTimeCalibration(pDB);
  else {
    cout << "ERROR: unknown tag: " << tag << endl;
    return nullptr;
  }
  return cal;
}

// ----------------------------------------------------------------------
int main(int argc, char* argv[]) {
  string uri;
  string gt("unset");
  string pattern("unset");
  int verbose = 0;
  string filterTag("unset");
  bool noPayloads = false;
  bool dump = false;
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "-u") == 0 && i + 1 < argc) uri = argv[++i];
    else if (strcmp(argv[i], "--uri") == 0 && i + 1 < argc) uri = argv[++i];
    else if (strcmp(argv[i], "-g") == 0 && i + 1 < argc) gt = argv[++i];
    else if (strcmp(argv[i], "--gt") == 0 && i + 1 < argc) gt = argv[++i];
    else if (strcmp(argv[i], "-p") == 0 && i + 1 < argc) pattern = argv[++i];
    else if (strcmp(argv[i], "--pat") == 0 && i + 1 < argc) pattern = argv[++i];
    else if (strcmp(argv[i], "-t") == 0 && i + 1 < argc) filterTag = argv[++i];
    else if (strcmp(argv[i], "--tag") == 0 && i + 1 < argc) filterTag = argv[++i];
    else if (strcmp(argv[i], "-v") == 0 && i + 1 < argc) verbose = atoi(argv[++i]);
    else if (strcmp(argv[i], "-n") == 0) noPayloads = true;
    else if (strcmp(argv[i], "-d") == 0) dump = true;
    else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
      printUsage(argv[0]);
      return 0;
    }
  }

  if (uri.empty()) {
    cerr << "Error: -u URI is required" << endl;
    printUsage(argv[0]);
    return 1;
  }

  cdbAbs* pDB = nullptr;
  if (uri.find("http://") == 0 || uri.find("https://") == 0) {
    pDB = new cdbRest(uri, verbose);
  } else {
    pDB = new cdbJSON(uri, verbose);
  }


  if (pattern != "unset" && filterTag == "unset" && gt == "unset") {
    vector<string> allGTs = pDB->readGlobalTags();
    for (const auto& igt : allGTs) {
      if (igt.find(pattern) != string::npos) {
        cout << igt << endl;
        string gtComment = pDB->getGlobalTagComment(igt);
        if (!gtComment.empty()) {
          cout << "    comment: " << wrapComment(gtComment, 60, "             ") << endl;
        }
        cout << endl;
  
      }
    }
    return 0;
  }

  if (filterTag != "unset") {
    vector<string> allGTs = pDB->readGlobalTags();
    int nmatch = 0;
    string tagComment("unset");
    for (const auto& igt : allGTs) {
      vector<string> tagsInGt = pDB->readTags(igt);
      bool hasExact = false;
      for (const auto& t : tagsInGt) {
        if (t == filterTag) {
          hasExact = true;
          tagComment = pDB->getTagComment(t);
          break;
        }
      }
      if (!hasExact) continue;
      nmatch++;
      string gtComment = pDB->getGlobalTagComment(igt);
      cout << setw(2) << nmatch << ") " << igt << endl;
      if (!gtComment.empty()) {
        cout << "    comment: " << wrapComment(gtComment, 60, "             ") << endl;
      }
      cout << endl;
    }
    

    if (tagComment != "unset") {
      cout << "Found " << nmatch << " GTs containing tag '" << filterTag << "' (exact match)" << endl;
      cout << "    comment: " << wrapComment(tagComment, 60, "             ") << endl;
    }

    if (nmatch == 0) {
      cerr << "cdbSummaryGT: no global tag lists tag '" << filterTag << "' (exact match)" << endl;
    }
    delete pDB;
    return (nmatch == 0) ? 1 : 0;
  }

  vector<string> allGTs = pDB->readGlobalTags();
  bool found = false;
  for (const auto& igt : allGTs) {
    if (igt == gt) {
      found = true;
      break;
    }
  }
  
  if (gt != "unset" && !found) {
    cerr << "cdbSummaryGT: GT '" << gt << "' not found in CDB" << endl;
    cerr << "Available GTs: ";
    for (size_t i = 0; i < allGTs.size(); i++) {
      if (i > 0) cerr << ", ";
      cerr << allGTs[i];
    }
    cerr << endl;
    delete pDB;
    return 1;
  }

  if (gt == "unset") {
    cout << "Available GTs:" << endl;
    for (size_t i = 0; i < allGTs.size(); i++) {
      cout << allGTs[i] << endl;
      string gtComment = pDB->getGlobalTagComment(allGTs[i]);
      if (!gtComment.empty()) {
        cout << "    comment: " << wrapComment(gtComment, 60, "             ") << endl;
      }
      cout << endl;
    }
    return 0;
  }

  vector<string> tags = pDB->readTags(gt);
  map<string, vector<int>> iovs = pDB->readIOVs(tags);
  string gtComment = pDB->getGlobalTagComment(gt);

  cout << "GT: " << gt << endl;
  cout << "  tags: " << tags.size() << endl;
  if (!gtComment.empty()) {
    cout << "  comment: " << wrapComment(gtComment, 60, "           ") << endl;  // 11 spaces to align
  }
  cout << endl;

  int cntTag(1);
  for (const auto& tag : tags) {
    auto it = iovs.find(tag);
    size_t iovLen = (it != iovs.end()) ? it->second.size() : 0;
    string tagComment = pDB->getTagComment(tag);

    if (dump) {
      cout << "**************************************************" << endl;
    }
    cout << setw(2) << cntTag++ << ") " << tag << endl;
    cout << "    IOV length: " << iovLen 
    << (iovLen == 0 ? " XXXXXXXXXX ERROR XXXXXXXXXX" : " ")
    << endl;

    // -- Alignment/quality payload size: read first payload and report detector units
    size_t payloadSize = 0;
    if (it != iovs.end() && !it->second.empty()) {
      int firstIov = it->second[0];
      string hash = "tag_" + tag + "_iov_" + to_string(firstIov);
      calAbs* cal = nullptr;
      cal = getCalClass(tag, pDB);
      if (cal) {
        cal->update(hash);
        payloadSize = cal->getPayloadSize();
        delete cal;
      }
    }
 
    if (tag.find("cablingmap") == 0) {
      cout << "    miscablings: " << payloadSize << endl;
    } else if (payloadSize > 0) {
      cout << "    detector units: " << payloadSize << endl;
    } 


    // -- skip the rest in case -n is specified
    if (noPayloads) {
      if (!tagComment.empty()) {
        cout << "    comment: " << wrapComment(tagComment, 60, "             ") << endl;
      }
      continue;
    }

    if (payloadSize > 0 || (string::npos != tag.find("cablingmap_"))) {
      // Default verbosity matches cdbPrintPayload, which prints the whole BLOB.
      if (dump && it != iovs.end()) {
        int dumpVerbose = verbose > 0 ? verbose : 10000;
        calAbs* calIov = getCalClass(tag, pDB);
        if (calIov) {
          for (int iov : it->second) {
            string hashIov = "tag_" + tag + "_iov_" + to_string(iov);
            calIov->update(hashIov);
            payload pl = calIov->getPayload(hashIov);
            cout << "    IOV " << setw(8) << iov << endl;
            cout << "hash:    " << pl.fHash << endl;
            cout << "comment: " << pl.fComment << endl;
            cout << "schema:  " << pl.fSchema << endl;
            cout << "date:    " << pl.fDate << endl;
            calIov->printBLOB(pl.fBLOB, dumpVerbose);
          }
          delete calIov;
        }
      }

      // -- If multiple IOVs: check all payload sizes are the same
      if (it != iovs.end() && it->second.size() > 1) {
        bool allSame = true;
        size_t firstSize = payloadSize;
        calAbs* calIov = getCalClass(tag, pDB);
        if (calIov) {
          for (size_t i = 1; i < it->second.size(); i++) {
            int iov = it->second[i];
            string hashIov = "tag_" + tag + "_iov_" + to_string(iov);
            calIov->update(hashIov);
            size_t sz = calIov->getPayloadSize();
            if (sz != firstSize) {
              if (allSame) cout << endl;  // break from "size" line before first mismatch
              allSame = false;
              cout << "    IOV " << setw(8) << iov << "  size mismatch: has " << sz << " (expected " << firstSize << ")" << endl;
            } else {
              ostringstream oss;
              oss << "    IOV " << setw(8) << iov << "  size matches: OK";
              string s = oss.str();
              s.resize(80, ' ');  // pad so \r overwrites any previous longer line
              cout << s << "\r" << flush;
            }
          }
          delete calIov;
        }
        if (allSame) {
          cout << endl << "    all IOVs same size: OK" << endl;
        }
      }

      // -- Quality vs alignment size check
      if (tag.find("pixelqualitylm") == 0 
          || tag.find("fibrequality") == 0 
          || tag.find("tilequality") == 0
          || tag.find("pixelefficiency") == 0
          || tag.find("pixeltimecalibration") == 0
          || tag.find("pixelmask") == 0
        ) {
        const char* alignPrefix = nullptr;
        if (tag.find("pixelqualitylm") == 0) {
          alignPrefix = "pixelalignment";
        } else if (tag.find("fibrequality") == 0) {
          alignPrefix = "fibrealignment";
        } else if (tag.find("tilequality") == 0) {
          alignPrefix = "tilealignment";
        } else if (tag.find("pixelefficiency") == 0) {
          alignPrefix = "pixelalignment";
        } else if (tag.find("pixeltimecalibration") == 0) {
          alignPrefix = "pixelalignment";
        } else if (tag.find("pixelmask") == 0) {
          alignPrefix = "pixelalignment";
        }
        string alignTag;
        for (const auto& t : tags) {
          if (t.size() >= strlen(alignPrefix) && t.compare(0, strlen(alignPrefix), alignPrefix) == 0) {
            alignTag = t;
            break;
          }
        }
        if (!alignTag.empty()) {
          auto itAlign = iovs.find(alignTag);
          if (itAlign != iovs.end() && !itAlign->second.empty()) {
            int firstIov = itAlign->second[0];
            string hashAlign = "tag_" + alignTag + "_iov_" + to_string(firstIov);
            calAbs* calAlign = nullptr;
            if (alignTag.find("pixelalignment") == 0) calAlign = new calPixelAlignment(pDB);
            else if (alignTag.find("fibrealignment") == 0) calAlign = new calFibreAlignment(pDB);
            else if (alignTag.find("mppcalignment") == 0) calAlign = new calMppcAlignment(pDB);
            else if (alignTag.find("tilealignment") == 0) calAlign = new calTileAlignment(pDB);
            if (calAlign) {
              calAlign->update(hashAlign);
              size_t alignSize = calAlign->getPayloadSize();
              delete calAlign;
              if (payloadSize == alignSize) {
                cout << "    agrees with alignment size" << endl;
              } else {
                cout << "    mismatch with alignment size (quality " << payloadSize 
                     << " vs alignment " << alignSize << ") XXXXXXXXXX ERROR XXXXXXXXXX" 
                     << endl;
              }
            }
          }
        }
      } else {
        cout << endl;
      }
    }

    if (!tagComment.empty()) {
      cout << "    comment: " << wrapComment(tagComment, 60, "             ") << endl;  // 13 spaces to align
    }
    cout << endl;
  }

  delete pDB;
  return 0;
}
