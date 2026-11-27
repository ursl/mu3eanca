#ifndef CDBUTIL_H
#define CDBUTIL_H

#include <vector>
#include <array>
#include <unistd.h>
#include <cstdarg>
#include <fstream>
#include <cstdint>

#include <string>

// ======================================================================
// string utilities
// ======================================================================
void replaceAll(std::string &s, const std::string &from, const std::string &to, size_t start_pos = 0);
void cleanupString(std::string &);
bool bothAreSpaces(char lhs, char rhs);
void rmSubString(std::string &sinput, const std::string &remove);
void rmPath(std::string &sInput);
void rtrim(std::string &s);
void ltrim(std::string &s);

std::string timeStamp(int format = 0);

// ======================================================================
// I/O for JSON files (to remove dependency on bsoncxx, drivers)
// ======================================================================
std::string jsFormat(std::vector<std::string>);
std::string jsFormat(std::vector<int>);
// port <= 0: http://host/detconfigs (via nginx on port 80)
// port > 0:  http://host:port/detconfigs (direct to Node/Express)
std::string detconfigsRestBase(const std::string& host, int port = 0);

// -- check if file exists
bool fileExists(const std::string& filename);

// True if path exists and is a directory
bool isDirectory(const std::string& path);

// True if <jsondir>/tags/<cdbTag> exists OR <payloaddir>/<cdbTag>/ is a directory.
// cdbTag is the full conditions tag (e.g. pixelqualitylm_datav6.5=2025V0), matching payloads/<tag>/...
bool cdbTagOrPayloadTreeExists(const std::string& jsondir, const std::string& payloaddir,
                               const std::string& cdbTag);

// -- payload path layout: payloads/<tag>/<block>/<hash>
//    Hash format: tag_<tagname>_iov_<runnumber>
//    Block: runnumber/1000 as 4-digit dir (0000=1-999, 0001=1000-1999, ...)
// Returns subpath "tag/block/hash" if parseable, else "hash" (flat fallback)
std::string payloadSubPathFromHash(const std::string& hash);

// Basename looks like tag_<tagname>_iov_<digits> (payload document hash / filename)
bool isPayloadHashBasename(const std::string& name);

// Payload JSON "link" value when it is a payload hash. Empty when absent.
// A symlink document stores this instead of BLOB and names the real payload.
std::string payloadLinkTarget(const std::string& jstring);

// Last path component (works with '/' separators)
std::string pathBaseName(const std::string& path);

// Join two path segments with a single '/'
std::string pathJoin(const std::string& a, const std::string& b);

// -- MongoDB BSON document limit ~16 MiB. If JSON "BLOB" (base64) exceeds this, syncMongo stores
//    bytes in GridFS (bucket payloadBlobs) and writes a thin payloads doc (blobStorage/gridfs).
inline constexpr std::size_t kMaxInlinePayloadB64Chars = 10 * 1024 * 1024;
inline constexpr const char* kPayloadGridFsBucketName = "payloadBlobs";

// -- runrecords path layout: runrecords/<block>/runRecord_<irun>.json
//    Block: irun/1000 as 4-digit dir (0000=1-999, 0001=1000-1999, ...)
// Returns subpath "block/runRecord_irun.json"
std::string runRecordSubPathFromRun(int irun);

// -- list all runRecord_*.json paths in baseDir (flat or block subdirs)
std::vector<std::string> allRunRecordPaths(const std::string& baseDir);

// -- list all payload files under baseDir (flat and payloads/<tag>/<block>/ per payloadSubPathFromHash)
std::vector<std::string> allPayloadPaths(const std::string& baseDir);

// -- get string (enclosed by double quotation marks) indexed by a single key
std::string jsonGetString(const std::string& jstring, const std::string& key);
// -- get string (enclosed by double quotation marks) indexed by a vector of keys
std::string jsonGetString(const std::string& jstring, const std::vector<std::string>& keys);
// -- this is for the runlog where the values are not string, but directly numbers
std::string jsonGetValue(const std::string& jstring, const std::string& key);
// -- this is for the run/detector.json, where the values are not strings, but directly numbers
std::string jsonGetValue(const std::string& jstring, const std::vector<std::string>& keys);
// -- normal base64 encoded (from rest/mongodb API)
std::string jsonGetCfgString(const std::string& jstring, const std::string& key);
// -- escaped " (\") embedded in string (from JSON API)
std::string jsonGetCfgStringEsc(const std::string& jstring, const std::string& key);
// -- get vector, contained in one string, indexed by single key
std::string jsonGetVector(const std::string& jstring, const std::string& key);
// -- get vector, contained in one string, indexed by a vector of keys
std::string jsonGetVector(const std::string& jstring, const std::vector<std::string>& key);
// -- get vector indexed by single key
std::vector<std::string> jsonGetValueVector(const std::string& jstring, const std::string& key);
// -- get vector indexed by a vector keys   // FIXME THIS IS NOT YET READY FOR USE!
std::vector<std::string> jsonGetVectorOfValues(const std::string& jstring, const std::vector<std::string>& keys);
// -- escape string for JSON value (backslash and double-quote)
std::string escapeJsonString(const std::string& s);

// ======================================================================
// BLOB utilities
// ======================================================================
int blob2Int(std::array<char,8> v);
unsigned int blob2UnsignedInt(std::array<char,8> v);
double blob2Double(std::array<char,8> v);
uint64_t blob2Uint64(std::array<char,8> v);

std::array<char,8> int2Blob(int a);
std::array<char,8> uint2Blob(unsigned int a);
std::array<char,8> double2Blob(double a);
std::array<char,8> uint642Blob(uint64_t a);
std::vector<char> string2Blob(std::string s);

std::array<char,8> getData(std::vector<char>::iterator &it);

// -- get string from data. A string is first 8 chars (int size) and then size*8chars(ASCII)
std::string        getStringData(std::vector<char>::iterator &it);

std::string dumpArray(std::array<char,8> v);
std::string dumpVector(std::vector<char> v);

void printArray(std::ofstream &OS, std::array<char,8> v);
void printVector(std::ofstream &OS, std::vector<char> v);


std::vector<std::string>  split(const std::string &s, char delim);
void split(const std::string &s, char delim, std::vector<std::string> &elems); // helper function for above


#endif
