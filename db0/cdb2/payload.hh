#ifndef PAYLOAD_h
#define PAYLOAD_h

#include <string>

class payload {
public:
  payload();
  void print(bool prtAll = true);
  std::string printString(bool prtAll = true);
  std::string json();
  
  std::string fHash;
  std::string fComment, fSchema;
  std::string fDate;
  std::string fBLOB;
  // Non-empty: this document stores no BLOB. fLink is the hash of the payload
  // whose BLOB is returned for this hash. Readers follow one hop.
  std::string fLink;
};

#endif
