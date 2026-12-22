#include <iostream>
#include <fstream>
#include <sstream>
#include <cstdlib>
#include <vector>
#include <string.h>
#include <algorithm>
#include <dirent.h>
#include <sys/stat.h>

#include "calFibreQualityV2.hh"

using namespace std;

// ----------------------------------------------------------------------
// fillQualityFibres
// ------------------
//
// LEGACY WILL BE REMOVED
// Functionality has moved into mkQualityPayloadsWithDetectorStatusJSON
// 
// Usage:
// ------
// ./bin/fillQualityFibres -f ~/Downloads/detector_status_run23752.json -p payloads -g datav9.0=2026V0
// ./bin/fillQualityFibres -d json -p payloads -g datav6.3=2025V0
//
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
vector<string> getStatusFiles(const string& dirname) {
  vector<string> files;
  DIR *dir = opendir(dirname.c_str());
  if (dir == nullptr) {
    cerr << "Error: Cannot open directory " << dirname << endl;
    return files;
  }

  struct dirent *entry;
  while ((entry = readdir(dir)) != nullptr) {
    if (entry->d_name[0] == '.') continue;
    string fullpath = dirname + "/" + string(entry->d_name);
    struct stat path_stat;
    if (stat(fullpath.c_str(), &path_stat) == 0 && S_ISREG(path_stat.st_mode)) {
      if (fullpath.find("detector_status_run") != string::npos
          && fullpath.find(".json") != string::npos) {
        files.push_back(fullpath);
      }
    }
  }
  closedir(dir);
  sort(files.begin(), files.end());
  return files;
}

// ----------------------------------------------------------------------
void createPayloadFromJSON(string filename, string payloaddir, string gt) {
  int runNumber = runFromStatusFilename(filename);
  if (runNumber < 0) {
    cout << "fillQualityFibres> Error, cannot read run number from " << filename << endl;
    return;
  }

  calFibreQualityV2 *cfq = new calFibreQualityV2();
  cfq->readJSON(filename);
  if (cfq->getPayloadSize() == 0) {
    cout << "fillQualityFibres> Error, no fibre constants in " << filename << endl;
    delete cfq;
    return;
  }

  string hash = string("tag_fibrequalityv2_") + gt + string("_iov_") + to_string(runNumber);
  string comment = "fibre quality V2 from " + filename;
  cout << "XXXXXXXXX createPayload with hash = " << hash
       << " comment = " << comment
       << " schema = " << cfq->getSchema()
       << " size = " << cfq->getPayloadSize() << endl;
  createPayload(hash, cfq, payloaddir, cfq->getSchema(), comment);
  delete cfq;
}

// ----------------------------------------------------------------------
int main(int argc, char *argv[]) {
  string dirname(""), filename(""), payloaddir(""), gt("datav6.3=2025V0");
  for (int i = 0; i < argc; i++) {
    if (!strcmp(argv[i], "-f")) {filename = argv[++i];}
    if (!strcmp(argv[i], "-d")) {dirname = argv[++i];}
    if (!strcmp(argv[i], "-g")) {gt = argv[++i];}
    if (!strcmp(argv[i], "-p")) {payloaddir = argv[++i];}
  }

  if (payloaddir == "") {
    cout << "Usage: fillQualityFibres -f detector_status_runRUN.json -p payloads [-g GT]" << endl;
    cout << "   or: fillQualityFibres -d json -p payloads [-g GT]" << endl;
    return 0;
  }

  if (filename != "") {
    createPayloadFromJSON(filename, payloaddir, gt);
    return 0;
  }

  if (dirname != "") {
    vector<string> files = getStatusFiles(dirname);
    for (const auto& file : files) {
      createPayloadFromJSON(file, payloaddir, gt);
    }
    return 0;
  }

  cout << "Usage: fillQualityFibres -f detector_status_runRUN.json -p payloads [-g GT]" << endl;
  return 0;
}
