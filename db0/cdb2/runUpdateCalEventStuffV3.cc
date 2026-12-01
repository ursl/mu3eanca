#include <iostream>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include <cstring>

#include <curl/curl.h>

#include "base64.hh"
#include "calEventStuffV3.hh"
#include "cdbRest.hh"
#include "cdbUtil.hh"

#include <nlohmann/json.hpp>

using json = nlohmann::ordered_json;
using namespace std;

// ----------------------------------------------------------------------
// runUpdateCalEventStuffV3
// ------------------------
// REST client (same transport as syncMu3eDB0). One payload per run:
//   tag_<tag>_iov_<run>
//
//   -m 1   Set reserveDouble SciFi_time_shifted.
//          Value is 8.0 when the run is listed in -F, otherwise 0.0.
//          An existing name is overwritten; a missing name is appended.
//          Each changed payload is read, deleted, and inserted again.
//
// Example:
//   ./bin/runUpdateCalEventStuffV3 -m 1 -u http://mu3edb0/cdb \
//       -t eventstuffv3_datav7.1=2026V1 -f 19000 -l 20000 \
//       -F ascii/261130-stepruns.out
//   Add -d to print the change and skip the POST.
// ----------------------------------------------------------------------

static const char* kSciFiName = "SciFi_time_shifted";
static const unsigned int kHeader = 0xdeadface;

// ---------------------------------------------------------------------
static size_t curlWrite(void* ptr, size_t size, size_t nmemb, void* userdata) {
  auto* s = static_cast<string*>(userdata);
  s->append(static_cast<char*>(ptr), size * nmemb);
  return size * nmemb;
}

// ---------------------------------------------------------------------
static string restBaseFromHost(const string& host) {
  if (host.find("://") != string::npos) {
    string b = host;
    while (!b.empty() && b.back() == '/') b.pop_back();
    return b;
  }
  return "http://" + host + "/cdb";
}

// ---------------------------------------------------------------------
static string urlEncode(const string& s) {
  CURL* curl = curl_easy_init();
  if (!curl) return s;
  char* e = curl_easy_escape(curl, s.c_str(), static_cast<int>(s.size()));
  string out = e ? e : "";
  if (e) curl_free(e);
  curl_easy_cleanup(curl);
  return out;
}

// ---------------------------------------------------------------------
struct HttpResult {
  long code{0};
  string body;
};

// ---------------------------------------------------------------------
static HttpResult httpRequest(const string& method, const string& url,
                              const string& body, const vector<string>& headers) {
  HttpResult r;
  CURL* curl = curl_easy_init();
  if (!curl) {
    r.body = "curl init failed";
    return r;
  }
  struct curl_slist* hdrs = nullptr;
  for (const auto& h : headers) hdrs = curl_slist_append(hdrs, h.c_str());
  curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
  curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method.c_str());
  if (method == "POST") {
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(body.size()));
  }
  curl_easy_setopt(curl, CURLOPT_HTTPHEADER, hdrs);
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWrite);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &r.body);
  CURLcode rc = curl_easy_perform(curl);
  if (rc != CURLE_OK) {
    r.code = 0;
    r.body = curl_easy_strerror(rc);
  } else {
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &r.code);
  }
  curl_slist_free_all(hdrs);
  curl_easy_cleanup(curl);
  return r;
}

// ---------------------------------------------------------------------
static void printUsage(const char* prog) {
  cout <<
    "runUpdateCalEventStuffV3 — edit calEventStuffV3 payloads through REST.\n"
    "\n"
    "  -m mode     1: set reserveDouble " << kSciFiName << "\n"
    "  -u, --host  REST base (default http://mu3edb0/cdb). A bare hostname\n"
    "              becomes http://<host>/cdb.\n"
    "  -t tag      Payload tag, e.g. eventstuffv3_datav7.1=2026V1\n"
    "  -f first    First run number\n"
    "  -l last     Last run number (default: first)\n"
    "  -F file     Runs that receive 8.0, one run number per line.\n"
    "              Every other run in -f..-l receives 0.0.\n"
    "  -d          Print the edit and do not DELETE/POST.\n"
    "\n"
    "The payload hash is tag_<tag>_iov_<run>. A run with no calEventStuffV3\n"
    "payload is skipped.\n"
    "\n"
    "Example:\n"
    "  " << prog << " -m 1 -u http://mu3edb0/cdb -t eventstuffv3_datav7.1=2026V1 \\\n"
    "      -f 19000 -l 20000 -F ascii/261130-stepruns.out\n"
    "\n";
}


// ---------------------------------------------------------------------
static bool loadStepRuns(const string& path, set<int>& runs) {
  ifstream in(path);
  if (!in) {
    cerr << "cannot open step-run file " << path << endl;
    return false;
  }
  string line;
  while (getline(in, line)) {
    stringstream ss(line);
    int run = 0;
    if (!(ss >> run)) continue;
    runs.insert(run);
  }
  cout << "step runs: " << runs.size() << " from " << path << endl;
  return true;
}

// ---------------------------------------------------------------------
static bool isEventStuffBlob(const string& blob) {
  if (blob.size() < 8) return false;
  vector<char> buffer(blob.begin(), blob.begin() + 8);
  vector<char>::iterator it = buffer.begin();
  return blob2UnsignedInt(getData(it)) == kHeader;
}

// ---------------------------------------------------------------------
static bool uploadPayload(const string& base, const payload& pl, bool dry) {
  json doc;
  doc["hash"] = pl.fHash;
  doc["comment"] = pl.fComment;
  doc["schema"] = pl.fSchema;
  doc["date"] = pl.fDate;
  doc["BLOB"] = base64_encode(pl.fBLOB);
  string body = doc.dump();

  if (dry) {
    cout << "dry-run, not uploaded " << pl.fHash
         << " blob " << pl.fBLOB.size() << " bytes" << endl;
    return true;
  }

  string delUrl = base + "/payloads/hash/" + urlEncode(pl.fHash);
  HttpResult del = httpRequest("DELETE", delUrl, "", {});
  if (del.code < 200 || del.code >= 300) {
    cerr << "delete " << pl.fHash << " failed HTTP " << del.code << " " << del.body << endl;
    return false;
  }

  string fileHeader = "X-Cdb-File: " + pl.fHash;
  HttpResult ins = httpRequest("POST", base + "/insert/payloads", body,
                               {"Content-Type: application/json", fileHeader});
  if (ins.code < 200 || ins.code >= 300) {
    cerr << "insert " << pl.fHash << " failed HTTP " << ins.code << " " << ins.body << endl;
    return false;
  }
  cout << "uploaded " << pl.fHash << " " << ins.body << endl;
  return true;
}

// ---------------------------------------------------------------------
static int mode1(cdbRest& db, const string& base, const string& tag,
                 int firstRun, int lastRun, const set<int>& stepRuns, bool dry) {
  calEventStuffV3 cal(&db);
  int nOk = 0, nSkip = 0, nFail = 0;
  for (int run = firstRun; run <= lastRun; ++run) {
    string hash = "tag_" + tag + "_iov_" + to_string(run);
    payload pl = db.getPayload(hash);
    if (pl.fHash != hash || !isEventStuffBlob(pl.fBLOB)) {
      cout << "skip " << run << " no calEventStuffV3 payload " << hash << endl;
      ++nSkip;
      continue;
    }

    cal.insertPayload(hash, pl);
    double value = stepRuns.count(run) ? 8.0 : 0.0;
    bool replaced = cal.setReserveDouble(kSciFiName, value);
    pl.fBLOB = cal.makeBLOB();
    cout << "run " << run << " " << kSciFiName << " "
         << (replaced ? "overwrite " : "add ")
         << (value == 8.0 ? "8.0" : "0.0") << endl;
    if (!uploadPayload(base, pl, dry)) ++nFail;
    else ++nOk;
  }
  cout << "mode 1 done  updated " << nOk
       << "  skipped " << nSkip
       << "  failed " << nFail << endl;
  return nFail == 0 ? 0 : 1;
}

// ---------------------------------------------------------------------
int main(int argc, char* argv[]) {
  int mode = -1;
  int firstRun = -1;
  int lastRun = -1;
  string host = "mu3edb0";
  string tag;
  string stepFile;
  bool dry = false;

  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) {
      printUsage(argv[0]);
      return 0;
    } else if (!strcmp(argv[i], "-m") && i + 1 < argc) {
      mode = atoi(argv[++i]);
    } else if ((!strcmp(argv[i], "-u") || !strcmp(argv[i], "--host")) && i + 1 < argc) {
      host = argv[++i];
    } else if (!strcmp(argv[i], "-t") && i + 1 < argc) {
      tag = argv[++i];
    } else if (!strcmp(argv[i], "-f") && i + 1 < argc) {
      firstRun = atoi(argv[++i]);
    } else if (!strcmp(argv[i], "-l") && i + 1 < argc) {
      lastRun = atoi(argv[++i]);
    } else if (!strcmp(argv[i], "-F") && i + 1 < argc) {
      stepFile = argv[++i];
    } else if (!strcmp(argv[i], "-d")) {
      dry = true;
    } else {
      cerr << "unknown option " << argv[i] << endl;
      printUsage(argv[0]);
      return 1;
    }
  }

  if (mode < 0) {
    printUsage(argv[0]);
    return 1;
  }
  if (mode != 1) {
    cerr << "mode " << mode << " is not implemented" << endl;
    printUsage(argv[0]);
    return 1;
  }
  if (tag.empty() || firstRun < 0) {
    cerr << "mode 1 needs -t tag and -f first" << endl;
    return 1;
  }
  if (lastRun < 0) lastRun = firstRun;
  if (lastRun < firstRun) {
    cerr << "last run " << lastRun << " is before first run " << firstRun << endl;
    return 1;
  }
  if (stepFile.empty()) {
    cerr << "mode 1 needs -F step-run file" << endl;
    return 1;
  }
  set<int> stepRuns;
  if (!loadStepRuns(stepFile, stepRuns)) return 1;

  string base = restBaseFromHost(host);
  cout << "REST ->" << base << "<-" << endl;
  cout << "tag " << tag << " runs " << firstRun << ".." << lastRun
       << (dry ? " dry-run" : "") << endl;

  curl_global_init(CURL_GLOBAL_DEFAULT);
  cdbRest db(base, 0);
  int status = mode1(db, base, tag, firstRun, lastRun, stepRuns, dry);
  curl_global_cleanup();
  return status;
}
