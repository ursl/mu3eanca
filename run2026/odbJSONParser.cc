#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <map>
#include <vector>
#include <cstdlib>

#include <nlohmann/json.hpp>

using namespace std;

// ----------------------------------------------------------------------
// This might become a tool to understand/debug parsing the ODB json dump

// ----------------------------------------------------------------------
int main(int argc, char* argv[]) {
  // -- comm and line parsing
  string jsonFile = "obd.json";
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "-j") == 0 || strcmp(argv[i], "--json") == 0) {
      jsonFile = argv[++i];
      break;
    }
  }

  ifstream INS(jsonFile);
  if (!INS.is_open()) {
    cout << "obdJSONParser> Error, file " << jsonFile << " not found" << endl;
    return 0;
  }

  nlohmann::json doc;
  try {
    doc = nlohmann::json::parse(INS);
  } catch (const nlohmann::json::exception& e) {
    cout << "obdJSONParser> Error parsing " << jsonFile << ": " << e.what() << endl;
    return 0;
  }
  INS.close();

  
   
  return 0;
}
