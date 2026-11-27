#include "cdbUtil.hh"

#include <sys/time.h>
#include <iostream>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <algorithm>
#include <unistd.h>
#include <cstring>
#include <cstdlib>
#include <dirent.h>
#include <sys/stat.h>


using namespace std;

namespace {

// ----------------------------------------------------------------------
void collectPayloadFilesRecursive(const string& dir, vector<string>& out) {
  DIR* folder = opendir(dir.c_str());
  if (!folder) return;
  struct dirent* entry;
  while ((entry = readdir(folder))) {
    string name(entry->d_name);
    if (name == "." || name == "..") continue;
    string full = dir + "/" + name;
    unsigned char dt = static_cast<unsigned char>(entry->d_type);
    if (dt == 0) {
      struct stat st;
      if (stat(full.c_str(), &st) != 0) continue;
      if (S_ISREG(st.st_mode)) {
        out.push_back(full);
      } else if (S_ISDIR(st.st_mode)) {
        collectPayloadFilesRecursive(full, out);
      }
      continue;
    }
    if (dt == 8) {  // DT_REG
      out.push_back(full);
    } else if (dt == 4) {  // DT_DIR
      collectPayloadFilesRecursive(full, out);
    }
  }
  closedir(folder);
}

}  // namespace


// ----------------------------------------------------------------------
void rtrim(string &s) {
  s.erase(find_if(s.rbegin(), s.rend(), [](unsigned char ch) {
    return !isspace(ch);
  }).base(), s.end());
}


// ----------------------------------------------------------------------
void ltrim(string &s) {
  s.erase(s.begin(), find_if(s.begin(), s.end(), [](unsigned char ch) {
    return !isspace(ch);
  }));
}


// ----------------------------------------------------------------------
int blob2Int(std::array<char,8> v) {
  char data[8] = {0};
  for (int i = 0; i < 8; ++i) data[i] = v[i];
  int a(0);
  memcpy(&a, data, sizeof a);
  return a;
}


// ----------------------------------------------------------------------
unsigned int blob2UnsignedInt(std::array<char,8> v) {
  char data[8] = {0};
  for (int i = 0; i < 8; ++i) data[i] = v[i];
  unsigned int a(0);
  memcpy(&a, data, sizeof a);
  return a;
}


// ----------------------------------------------------------------------
double blob2Double(std::array<char,8> v) {
  char data[8] = {0};
  for (int i = 0; i < 8; ++i) data[i] = v[i];
  double a(0.0);
  memcpy(&a, data, sizeof a);
  return a;
}

// ----------------------------------------------------------------------
uint64_t blob2Uint64(std::array<char,8> v) {
  char data[8] = {0};
  for (int i = 0; i < 8; ++i) data[i] = v[i];
  uint64_t a(0);
  memcpy(&a, data, sizeof a);
  return a;
}

// ----------------------------------------------------------------------
std::array<char,8> int2Blob(int a) {
  char data[8] = {0};
  memcpy(data, &a, sizeof a);
  array<char,8> v;
  for (int i = 0; i < 8; ++i) v[i] = data[i];
  return v;
}

// ----------------------------------------------------------------------
std::array<char,8> uint2Blob(unsigned int a) {
  char data[8] = {0};
  memcpy(data, &a, sizeof a);
  array<char,8> v;
  for (int i = 0; i < 8; ++i) v[i] = data[i];
  return v;
}


// ----------------------------------------------------------------------
std::array<char,8> double2Blob(double a) {
  char data[8] = {0};
  memcpy(data, &a, sizeof a);
  array<char,8> v;
  for (int i = 0; i < 8; ++i) v[i] = data[i];
  return v;
}


// ----------------------------------------------------------------------
std::array<char,8> uint642Blob(uint64_t a) {
  char data[8] = {0};
  memcpy(data, &a, sizeof a);
  array<char,8> v;
  for (int i = 0; i < 8; ++i) v[i] = data[i];
  return v;
}


// ----------------------------------------------------------------------
std::vector<char> string2Blob(std::string s) {
  std::vector<char> v;
  auto append = [&v](const std::array<char,8>& a) {
    v.insert(v.end(), a.begin(), a.end());
  };
  append(int2Blob(static_cast<int>(s.size())));
  for (unsigned char c : s) append(int2Blob(static_cast<int>(c)));
  return v;
}

// ----------------------------------------------------------------------
std::array<char,8> getData(vector<char>::iterator &it) {
  array<char,8> v;
  for (unsigned int i = 0; i < 8; ++i) {
    v[i] = *it;
    ++it;
  }
  return v;
}

// ----------------------------------------------------------------------
std::string getStringData(std::vector<char>::iterator &it) {
  int size = blob2Int(getData(it));
  string s(size, ' ');
  for (int i = 0; i < size; ++i) {
    std::array<char,8> c = getData(it);
    int ichar = blob2Int(c);
    s[i] = static_cast<char>(ichar);
  }
  return s;
}

// ----------------------------------------------------------------------
string dumpArray(std::array<char,8> v) {
  stringstream sstr;
  for (auto it: v) sstr << it;
  return sstr.str();
}

// ----------------------------------------------------------------------
string dumpVector(std::vector<char> v) {
  stringstream sstr;
  for (auto it: v) sstr << it;
  return sstr.str();
}

// ----------------------------------------------------------------------
void printArray(ofstream &OS, std::array<char,8> v) {
  for (auto it: v) OS << it;
}

// ----------------------------------------------------------------------
void printVector(ofstream &OS, std::vector<char> v) {
  for (auto it: v) OS << it;
}

// ----------------------------------------------------------------------
string jsFormat(vector<string> v) {
  stringstream sstr;
  sstr << "[ ";
  for (unsigned int i = 0; i < v.size(); ++i) {
    if (i + 1 < v.size()) {
      sstr << "\"" << v[i] << "\", ";
    } else {
      sstr << "\"" << v[i] << "\"";
    }
  }
  sstr << " ]";
  return sstr.str();
}


// ----------------------------------------------------------------------
string jsFormat(vector<int> v) {
  stringstream sstr;
  sstr << "[ ";
  for (unsigned int i = 0; i < v.size(); ++i) {
    if (i + 1 < v.size()) {
      sstr << v[i] << ", ";
    } else {
      sstr << v[i];
    }
  }
  sstr << " ]";
  return sstr.str();
}

// ----------------------------------------------------------------------
//std::string jsFormat(std::vector<int>);
//std::string jsFormat(std::vector<double>);



// ----------------------------------------------------------------------
void replaceAll(string &str, const string &from, const string &to, size_t start_pos) {
  if (from.empty()) return;
  while((start_pos = str.find(from, start_pos)) != string::npos) {
    str.replace(start_pos, from.length(), to);
    start_pos += to.length(); // In case 'to' contains 'from', like replacing 'x' with 'yx'
  }
}


// ----------------------------------------------------------------------
void cleanupString(string &s) {
  replaceAll(s, "\t", " ");
  string::size_type s1 = s.find("#");
  if (string::npos != s1) s.erase(s1);
  if (0 == s.length()) return;
  string::iterator new_end = unique(s.begin(), s.end(), bothAreSpaces);
  s.erase(new_end, s.end());
  if (s.substr(0, 1) == string(" ")) s.erase(0, 1);
  if (s.substr(s.length()-1, 1) == string(" ")) s.erase(s.length()-1, 1);
}


// ----------------------------------------------------------------------
bool bothAreSpaces(char lhs, char rhs) {
  return (lhs == rhs) && (lhs == ' ');
}


// ----------------------------------------------------------------------=
void rmSubString(string &sInput, const string &sub) {
  string::size_type foundpos = sInput.find(sub);
  if (foundpos != string::npos)  {
    sInput.erase(sInput.begin() + foundpos, sInput.begin() + foundpos + sub.length());
  }
}

// ----------------------------------------------------------------------=
void rmPath(string &sInput) {
  string::size_type foundpos = sInput.find("/");
  while(string::npos != foundpos) {
    sInput.erase(sInput.begin(), sInput.begin() + foundpos + 1);
    foundpos = sInput.find("/");
  }
}


// ----------------------------------------------------------------------
bool fileExists(const string& filename) {
  // Method 1: Using POSIX access() function (lightweight, POSIX standard)
  if (access(filename.c_str(), F_OK) == 0) {
    return true;
  }
  
  // Method 2: Fallback using ifstream (C++ standard, more portable)
  ifstream file(filename.c_str());
  if (file.good()) {
    file.close();
    return true;
  }
  
  return false;
}


// ----------------------------------------------------------------------
bool isDirectory(const string& path) {
  struct stat st;
  if (stat(path.c_str(), &st) != 0) {
    return false;
  }
  return S_ISDIR(st.st_mode) != 0;
}


// ----------------------------------------------------------------------
bool cdbTagOrPayloadTreeExists(const string& jsondir, const string& payloaddir, const string& cdbTag) {
  if (cdbTag.empty()) {
    return false;
  }
  string tagFile = pathJoin(pathJoin(jsondir, "tags"), cdbTag);
  if (fileExists(tagFile)) {
    return true;
  }
  string payloadTagDir = pathJoin(payloaddir, cdbTag);
  if (isDirectory(payloadTagDir)) {
    return true;
  }
  return false;
}


// ----------------------------------------------------------------------
string payloadSubPathFromHash(const string& hash) {
  // Hash format: tag_<tagname>_iov_<runnumber>
  const string prefix("tag_");
  const string suffix("_iov_");
  if (hash.size() < prefix.size() + suffix.size() + 1) return hash;
  if (hash.compare(0, prefix.size(), prefix) != 0) return hash;
  string::size_type pos = hash.rfind(suffix);
  if (pos == string::npos) return hash;
  string tag = hash.substr(prefix.size(), pos - prefix.size());
  string iovStr = hash.substr(pos + suffix.size());
  if (iovStr.empty()) return hash;
  int iov = atoi(iovStr.c_str());
  if (iov < 0) return hash;
  int block = iov / 1000;
  stringstream ss;
  ss << setfill('0') << setw(4) << block;
  return tag + "/" + ss.str() + "/" + hash;
}


// ----------------------------------------------------------------------
bool isPayloadHashBasename(const string& name) {
  const string pre("tag_");
  const string mid("_iov_");
  if (name.size() < pre.size() + mid.size() + 1) return false;
  if (name.compare(0, pre.size(), pre) != 0) return false;
  string::size_type pos = name.rfind(mid);
  if (pos == string::npos || pos < pre.size()) return false;
  string num = name.substr(pos + mid.size());
  if (num.empty()) return false;
  for (char c : num) {
    if (c < '0' || c > '9') return false;
  }
  return true;
}


// ----------------------------------------------------------------------
string payloadLinkTarget(const string& jstring) {
  // A real payload's base64 BLOB can contain the characters "link".
  // The key, when present, is written before BLOB.
  string head = jstring;
  string::size_type blob = jstring.find("\"BLOB\"");
  if (blob != string::npos) head = jstring.substr(0, blob);
  const string key = "\"link\"";
  string::size_type s0 = head.find(key);
  if (s0 == string::npos) return "";
  s0 = head.find(':', s0 + key.size());
  if (s0 == string::npos) return "";
  s0 = head.find('"', s0 + 1);
  if (s0 == string::npos) return "";
  string::size_type s1 = head.find('"', s0 + 1);
  if (s1 == string::npos || s1 <= s0 + 1) return "";
  string v = head.substr(s0 + 1, s1 - s0 - 1);
  if (!isPayloadHashBasename(v)) return "";
  return v;
}


// ----------------------------------------------------------------------
string pathBaseName(const string& path) {
  if (path.empty()) return string();
  string::size_type p = path.rfind('/');
  if (p == string::npos) return path;
  return path.substr(p + 1);
}


// ----------------------------------------------------------------------
string pathJoin(const string& a, const string& b) {
  if (a.empty()) return b;
  if (!a.empty() && a.back() == '/') return a + b;
  return a + "/" + b;
}


// ----------------------------------------------------------------------
string runRecordSubPathFromRun(int irun) {
  if (irun < 0) return string("runRecord_") + to_string(irun) + ".json";
  int block = irun / 1000;
  stringstream ss;
  ss << setfill('0') << setw(4) << block;
  return ss.str() + "/runRecord_" + to_string(irun) + ".json";
}


// ----------------------------------------------------------------------
vector<string> allRunRecordPaths(const string& baseDir) {
  vector<string> vfiles;
  DIR *folder = opendir(baseDir.c_str());
  if (folder == NULL) return vfiles;
  struct dirent *entry;
  const string prefix("runRecord_");
  const string suffix(".json");
  auto isRunRecordFile = [&prefix, &suffix](const string& name) {
    return name.size() > prefix.size() + suffix.size() &&
           name.compare(0, prefix.size(), prefix) == 0 &&
           name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0;
  };
  auto is4DigitBlock = [](const string& name) {
    if (name.size() != 4) return false;
    for (char c : name) if (c < '0' || c > '9') return false;
    return true;
  };
  while ((entry = readdir(folder))) {
    string name(entry->d_name);
    if (name == "." || name == "..") continue;
    bool isFile = (entry->d_type == 8);
    bool isDir = (entry->d_type == 4);
    if (entry->d_type == 0) isFile = isDir = true;
    if (isFile && isRunRecordFile(name)) vfiles.push_back(baseDir + "/" + name);
    if (isDir && is4DigitBlock(name)) {
      string subpath = baseDir + "/" + name;
      DIR *sub = opendir(subpath.c_str());
      if (sub) {
        struct dirent *subentry;
        while ((subentry = readdir(sub))) {
          string subname(subentry->d_name);
          if ((subentry->d_type == 8 || subentry->d_type == 0) && isRunRecordFile(subname))
            vfiles.push_back(subpath + "/" + subname);
        }
        closedir(sub);
      }
    }
  }
  closedir(folder);
  sort(vfiles.begin(), vfiles.end());
  return vfiles;
}


// ----------------------------------------------------------------------
vector<string> allPayloadPaths(const string& baseDir) {
  vector<string> vfiles;
  collectPayloadFilesRecursive(baseDir, vfiles);
  sort(vfiles.begin(), vfiles.end());
  return vfiles;
}


// ----------------------------------------------------------------------
vector<string> split(const string &s, char delim) {
  vector<string> elems;
  split(s, delim, elems);
  return elems;
}


// ----------------------------------------------------------------------
void /*vector<string>&*/ split(const string &s, char delim, vector<string> &elems) {
  stringstream ss(s);
  string item;
  while (getline(ss, item, delim)) {
    elems.push_back(item);
  }
  //  return elems;
}


// ----------------------------------------------------------------------
string jsonGetValue(const string& jstring, const string& key) {
  string::size_type s0 = jstring.find(key);
  s0 = jstring.find(":", s0+key.length());
  string::size_type s1 = jstring.find(",", s0);
  string::size_type s2 = jstring.find("}", s0);
  string result("parseError");
  if (string::npos != s1) {
    result = jstring.substr(s0+1, s1-s0-1);
  } else {
    result = jstring.substr(s0+1, s2-s0);
    return result;
  }
  ltrim(result);
  rtrim(result);
  replaceAll(result, "\"", "");
  return result;
}


// ----------------------------------------------------------------------
string jsonGetString(const string& jstring, const string& key) {
  const bool DBX(false);
  string result("parseError");
  if (DBX) cout << "jsonGetString key = " << key << endl;
  string::size_type s0 = jstring.find(key);
  if (string::npos == s0) return result;
  s0 = jstring.find(":", s0+key.length());
  s0 = jstring.find("\"", s0+1);
  string::size_type s1 = jstring.find("\"", s0+1);

  if (DBX)   cout << "s0: " << s0 << " s1: " << s1 << endl;
  if (string::npos != s1) {
    result = jstring.substr(s0, s1-s0);
  } 

  if (DBX) cout << "result ->" << result << "<-" << endl;
  ltrim(result);
  rtrim(result);
  replaceAll(result, "\"", "");
  if (DBX) cout << "result ->" << result << "<-" << endl;
  return result;
}


// ----------------------------------------------------------------------
string jsonGetString(const string& jstring, const vector<string>& keys) {
  const bool DBX(false);
  if (DBX) {
    cout << "jsonGetString keys = ";
    for (auto it: keys) cout << it << ",";
    cout << endl;
  }
  string::size_type s0(0);
  string result("parseError");
  for (unsigned int i = 0; i < keys.size(); ++i) {
    string key = string("\"") + keys[i] + string("\"");
    s0 = jstring.find(key, s0);
    if (string::npos == s0) return result;
    s0 = jstring.find(":", s0+key.length());
  }
  s0 = jstring.find("\"", s0+1);
  string::size_type s1 = jstring.find("\"", s0+1);
  if (DBX)   cout << "s0: " << s0 << " s1: " << s1 << endl;
  if (string::npos != s1) {
    result = jstring.substr(s0, s1-s0);
  }
  if (DBX) cout << "result ->" << result << "<-" << endl;
  ltrim(result);
  rtrim(result);
  replaceAll(result, "\"", "");
  if (DBX) cout << "result ->" << result << "<-" << endl;
  return result;
}


// ----------------------------------------------------------------------
string jsonGetValue(const string& jstring, const vector<string>& keys) {
  const bool DBX(false);
  if (DBX) {
    cout << "jsonGetString keys = ";
    for (auto it: keys) cout << it << ",";
    cout << endl;
  }
  string::size_type s0(0);
  string result("parseError");
  for (unsigned int i = 0; i < keys.size(); ++i) {
    string key = string("\"") + keys[i] + string("\"");
    s0 = jstring.find(key, s0);
    if (string::npos == s0) return result;
  }
  if (DBX) cout << "s0: " << s0 << endl;
  s0 = jstring.find(":", s0+1);
  ++s0;
  string::size_type s1 = jstring.find(",", s0);
  string::size_type s2 = jstring.find("}", s0);
  if (DBX)   cout << "s0: " << s0 << " s1: " << s1 << " s2: " << s2 << endl;
  if ((string::npos != s1) && (s1 < s2)) {
    if (DBX) cout << "found looking at ->" << jstring << "<-" << endl;
    result = jstring.substr(s0, s1-s0);
  } else {
    result = jstring.substr(s0, s2-s0);
  }
  if (DBX) cout << "result ->" << result << "<-" << endl;
  ltrim(result);
  rtrim(result);
  replaceAll(result, "\"", "");
  if (DBX) cout << "result ->" << result << "<-" << endl;
  return result;
}


// ----------------------------------------------------------------------
string jsonGetCfgString(const std::string& jstring, const std::string& key) {
  string::size_type s0 = jstring.find(key);
  s0 = jstring.find(":", s0);
  s0 = jstring.find("\"", s0);
  string result = jstring.substr(s0);
  ltrim(result);

  // -- there is another } to trim
  result.pop_back();
  replaceAll(result, "\"", "");
  return result;
}


// ----------------------------------------------------------------------
string jsonGetCfgStringEsc(const std::string& jstring, const std::string& key) {
  string::size_type s0 = jstring.find(key);
  s0 = jstring.find(":", s0);
  s0 = jstring.find("\"", s0);
  string result = jstring.substr(s0);
  ltrim(result);

  // -- magic to form the resulting string
  result.pop_back(); // remove an end
  result.erase(0, 1); // remove front char
  replaceAll(result, "\\n", "\n"); // remove all escaped newlines
  replaceAll(result, "\\", ""); // remove all escaped double quotes
  result.pop_back();
  result.pop_back();
  return result;
}


// ----------------------------------------------------------------------
vector<string> jsonGetValueVector(const string& jstring, const string& key) {
  vector<string> result;
  string::size_type s0(0);
  while (string::npos != s0) {
    s0 = jstring.find(key, s0);
    if (string::npos == s0) break;
    s0 = jstring.find(":", s0);
    if (string::npos == s0) break;
    s0 = jstring.find("\"", s0);
    if (string::npos == s0) break;
    string::size_type s1 = jstring.find(",", s0 + key.length() + 2);
    string::size_type s2 = jstring.find("}", s0 + key.length() + 2);
    string sresult;
    if (string::npos != s1) {
      sresult = jstring.substr(s0, s1-s0);
      s0 = s1;
    } else {
      sresult = jstring.substr(s0, s2-s0);
      s0 = s2;
    }
    ltrim(sresult);
    rtrim(sresult);
    replaceAll(sresult, "\"", "");
    result.push_back(sresult);
  }
  return result;
}


// ----------------------------------------------------------------------
string jsonGetVector(const string& jstring, const string& key) {
  //cout << "jsonGetVector> key = " << key << " jstring = " << jstring << endl;
  // Match a JSON object key, not a bare substring (e.g. "iovs" inside tag
  // names like foo_iovs_bar must not match before the real "iovs" field).
  string searchKey = key;
  if (!key.empty() && key.front() != '"') {
    searchKey = string("\"") + key + string("\"");
  }
  string::size_type s0 = jstring.find(searchKey);
  if (string::npos == s0) {
    cout << "jsonGetVector> parse error (key not found)" << endl;
    return string("parseError");
  }
  s0 = jstring.find(":", s0);
  if (string::npos == s0) {
    cout << "jsonGetVector> parse error (no ':' after key)" << endl;
    return string("parseError");
  }
  string::size_type s1 = jstring.find("[", s0);
  string::size_type s2 = jstring.find("]", s0);
  string result("parseError");
  if (string::npos != s1 && string::npos != s2) {
    result = jstring.substr(s1+1, s2-s1-1);
  } else {
    cout << "jsonGetVector> parse error" << endl;
    return result;
  }
  ltrim(result);
  rtrim(result);
  replaceAll(result, "\"", "");
  replaceAll(result, " ", "");
  return result;
}


// ----------------------------------------------------------------------
string jsonGetVector(const string& jstring, const vector<string>& keys) {
  const bool DBX(false);
  if (DBX) {
    cout << "jsonGetString keys = ";
    for (auto it: keys) cout << it << ",";
    cout << endl;
  }
  string::size_type s0(0);
  for (unsigned int i = 0; i < keys.size(); ++i) {
    string key = string("\"") + keys[i] + string("\"");
    s0 = jstring.find(key, s0);
    if (string::npos == s0) break;
    s0 = jstring.find(":", s0+key.length());
  }
  //  s0 = jstring.find("\"", s0+1);

  string::size_type s1 = jstring.find("[", s0);
  string::size_type s2 = jstring.find("]", s0);
  string result("parseError");
  if (string::npos != s1 && string::npos != s2) {
    result = jstring.substr(s1+1, s2-s1-1);
  } else {
    cout << "jsonGetVector> did not find keys: ";
    for (auto it: keys) cout << it << ",";
    cout << endl;
    return result;
  }
  if (DBX) cout << "result ->" << result << "<-" << endl;
  ltrim(result);
  rtrim(result);
  replaceAll(result, "\"", "");
  replaceAll(result, " ", "");
  if (DBX) cout << "result ->" << result << "<-" << endl;
  return result;
}



// ----------------------------------------------------------------------
vector<string> jsonGetVectorOfValues(const string& jstring, const vector<string>& keys) {
  // FIXME THIS IS NOT YET READY FOR USE!
  vector<string> result;
  const bool DBX(true);
  
  if (DBX) {
    cout << "jstring.size() = " << jstring.size() << endl;
    cout << "jsonGetVectorVector keys = ";
    for (auto it: keys) cout << it << ",";
    cout << endl;
  }
  
  string::size_type s0(0);
  // -- loop over entire string
  while (string::npos != s0 && s0 != jstring.size()) {
    // -- find all keys of the vector   
    for (unsigned int i = 0; i < keys.size(); ++i) {
      string key = string("\"") + keys[i] + string("\"");
      if (DBX) cout << "key = " << key << " s0 = " << s0 << endl;
      s0 = jstring.find(key, s0);
      if (DBX) cout << "  found it at s0 = " << s0 << endl;
      if (string::npos == s0) break;
      s0 = jstring.find(":", s0+key.length());
      if (DBX) cout << "past a : at s0 = " << s0 << endl;
    }
    if (DBX) cout << "s0 = " << s0 << endl;
    if (string::npos == s0) break;
    s0 = jstring.find(":", s0)+1;
    if (string::npos == s0) break;
    string::size_type s1 = jstring.find(",", s0 + 2);
    string::size_type s2 = jstring.find("}", s0 + 2);
    string sresult;
    if (string::npos != s1) {
      sresult = jstring.substr(s0, s1-s0);
      s0 = s1;
    } else {
      sresult = jstring.substr(s0, s2-s0);
      s0 = s2;
    }
    ltrim(sresult);
    rtrim(sresult);
    replaceAll(sresult, "\"", "");
    if (DBX) cout << "found result ->" << sresult << "<-, s0 = " << s0 << endl;
    result.push_back(sresult);

  }
  
  return result;
}


// ----------------------------------------------------------------------
string escapeJsonString(const string& s) {
  string r;
  for (char c : s) {
    if (c == '\\') r += "\\\\";
    else if (c == '"') r += "\\\"";
    else r += c;
  }
  return r;
}


// ----------------------------------------------------------------------
string timeStamp(int format) {
  time_t t;
  time(&t);

  // strftime(buffer, sizeof(buffer), "%X", localtime_r(&t, &r));
  struct timeval tv;
  gettimeofday(&tv, 0);

  tm *ltm = localtime(&t);
  int year  = 1900 + ltm->tm_year;
  int month = 1 + ltm->tm_mon;
  int day   = ltm->tm_mday;
  int hour  = ltm->tm_hour;
  int min   = ltm->tm_min;
  int sec   = ltm->tm_sec;
  std::stringstream result;
  if (0 == format) {
    result << year << "-"
           << std::setfill('0') << std::setw(2) << month << "-"
           << std::setfill('0') << std::setw(2) << day << " "
           << std::setfill('0') << std::setw(2) << hour << ":"
           << std::setfill('0') << std::setw(2) << min << ":"
           << std::setfill('0') << std::setw(2) << sec;
  }
  return result.str();
}


// ----------------------------------------------------------------------
string detconfigsRestBase(const string& host, int port) {
  if (port > 0) {
    return "http://" + host + ":" + to_string(port) + "/detconfigs";
  }
  return "http://" + host + "/detconfigs";
}
