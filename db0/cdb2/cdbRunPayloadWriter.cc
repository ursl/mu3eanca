#include "cdbPayloadWriter.hh"

#include <iostream>
#include <string.h>

#include <dirent.h>

#include <string>

using namespace std;

// ----------------------------------------------------------------------
// cdbRunPayloadWriter
// -------------------
// 
// This is basically a "run" executable for cdbPayloadWriter and 
// special calls there (in particular the creation of code segments
// for the creation of lists of sensor, tile, and fibre IDs)
// 
// Furthermore
// - pixelmask payloads
//
// Usage examples
// ./bin/cdbRunPayloadWriter -m 2025 -c fibrealignment -f ascii/mu3e_alignment_mcidealv6.5.root -a "as installed in 2025" -p ~/data/mu3e/cdb/payloads -g datav6.5=2025V1
// ./bin/cdbRunPayloadWriter -t datav6.9=2025V0 -a "all frames with perfect data for all subsystems" -p payloads -d /Users/ursl/data/mu3e/run2025/rawv2 -i 1 -c eventstuffv2
//
// ./bin/cdbRunPayloadWriter -m eventstuffv2-ideal -f eventstuff-ideal-test.json
// ./bin/cdbRunPayloadWriter -c eventstuffv2 -a "ideal tag, for inclusion of skipped header bug for pixels" -t mcidealv6.9 -i 1 
// ./bin/cdbRunPayloadWriter -c eventstuffv2 -d ~/data/mu3e/run2025/rawv2 -a "includes skipped header bug for pixels, but nothing on fibres of tiles" -t datav6.9=2025V0 
// 
// ./bin/cdbRunPayloadWriter -m pixelmask-ideal -a "ideal tag, for completeness only" -t mcidealv6.9 -i 1
// 
// ./bin/cdbRunPayloadWriter -m cablingmap-ideal -f ascii/cablingMap-ideal.json  -a "nothing to be swapped"
// ./bin/cdbRunPayloadWriter -c cablingmap -f ascii/cablingMap-ideal.json -p payloads -a "ideal cabling map for 2026 with all subsystems" -t datav8.a=2026V0 -i 1
// ./bin/cdbRunPayloadWriter -m cablingmap-2026swap -f ascii/cablingMap-ideal.json -p payloads -a "2026 cabling map with sensor id swap" -t datav8.a=2026V0 -i 1
// 
// ./bin/cdbRunPayloadWriter -m detsetupv1-ideal -f ascii/mcrealisticv8.0-sim-conf17.root -a "detsetupv1-v8.a-MagnetOn"
// ./bin/cdbRunPayloadWriter -m detsetupv1-ideal -f ascii/mcrealisticv8.0-sim-conf17.root -a "detsetupv1-v8.a-MagnetOff"
// ./bin/cdbRunPayloadWriter -c detsetupv1 -f ascii/detector-detsetupv1-v8.a-MagnetOff.json -t datav8.a=2026V0 -i 1 -a "Magnet off initially"
// ----------------------------------------------------------------------


// ----------------------------------------------------------------------
int main(int argc, const char* argv[]) {
  // -- command line arguments 
  string mode("nada");
  string filename("unset");

  string uri("/Users/ursl/data/mu3e/test-cdb");
  string tagname("unset");
  string inputfiledir("unset");
  string annotation("unset");
  string payloaddir(".");
  int iov(1);
  
  for (int i = 0; i < argc; i++) {
    if (!strcmp(argv[i], "-a")) {  annotation = argv[++i];  }
    if (!strcmp(argv[i], "-d")) {  inputfiledir = argv[++i];  }
    if (!strcmp(argv[i], "-f")) {  filename = argv[++i];  }
    if (!strcmp(argv[i], "-i")) {  iov = atoi(argv[++i]);  }
    if (!strcmp(argv[i], "-m")) {  mode = argv[++i];  }
    if (!strcmp(argv[i], "-p")) {  payloaddir = argv[++i];  }
    if (!strcmp(argv[i], "-t")) {  tagname = argv[++i];  }
    if (!strcmp(argv[i], "-u")) {  uri = argv[++i];  }
  }

  cdbPayloadWriter writer;

  // -- first filter out the ID writing (not payloads!)
  if (mode == "createsensorids") {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m createsensorids -f filename" << endl;
      return 0;
    }
    writer.createSensorIDs(filename);
    return 0;
  }

  if (mode == "createtileids") {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m createtileids -f filename" << endl;
      return 0;
    }
    writer.createTileIDs(filename);
    return 0;
  }

  if (mode == "createfibreids") {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m createfibreids -f filename" << endl;
      return 0;
    }
    writer.createFibreIDs(filename);
    return 0;
  }

  // -- pixeltimecalibration
  if (mode == "pixeltimecalibration") {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m pixeltimecalibration -f filename" << endl;
      return 0;
    }
    writer.writePixelTimeCalibrationIdealInput(filename, mode);
    return 0;
  }
  
  // -- pixeltimecalibration ideal input
  if (mode == "pixeltimecalibration-ideal") {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m pixeltimecalibration-ideal -f filename [-t filterMode]" << endl;
      return 0;
    }
    string filter = (tagname != "unset") ? tagname : string("ideal");
    writer.writePixelTimeCalibrationIdealInput(filename, filter);
    return 0;
  }

  // -- pixelefficiency ideal input
  if (mode == "pixelefficiency-ideal") {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m pixelefficiency-ideal -f filename [-t filterMode]" << endl;
      return 0;
    }
    string filter = (tagname != "unset") ? tagname : string("ideal");
    writer.writePixelEfficiencyIdealInput(filename, filter);
    return 0;
  }
  
  // -- pixelmask. -i 1 (the default) writes the ideal payload; a larger -i writes that IOV from -d.
  if (mode.find("pixelmask") != string::npos) {
    if (iov > 1 && inputfiledir == "unset") {
      cout << "Error: inputfiledir is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -u <CDBPATH> -m pixelmask -d <inputfiledir> -i <iov>" << endl;
      return 0;
    }
    if (uri == "unset") {
      cout << "Error: uri is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -u <CDBPATH> -m pixelmask -d <inputfiledir> -i <iov>" << endl;
      return 0;
    }
    if (iov == 1) {
      writer.writePixelMaskIdealPayload(uri+"/payloads/", tagname, annotation, mode);
     return 0;
    } else {
      writer.writePixelMaskPayloads(uri+"/payloads/", tagname, inputfiledir, annotation, iov);
      return 0;
    }
  }
  
  // -- IDEAL eventstuffv2 
  if (string::npos != mode.find("eventstuffv2") && string::npos != mode.find("ideal")) {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m eventstuffv2-ideal -f filename" << endl;
      return 0;
    }
    writer.writeEventStuffV2IdealInput(filename, mode);
    return 0;
  }

   // -- single eventstuffv2 
   if (string::npos != mode.find("eventstuffv2")) {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m eventstuffv2 -f filename" << endl;
      return 0;
    }
    cout << "== cdbRunPayloadWriter::main> writing eventstuffv2 payloads" << endl;
    cout << "   uri: " << uri << endl;
    cout << "   tagname: " << tagname << endl;
    cout << "   filename: " << filename << endl;
    cout << "   annotation: " << annotation << endl;
    cout << "   iov: " << iov << endl;
    writer.writeEventStuffV2Payloads(uri+"/payloads/", tagname, filename, annotation, iov);
    return 0;
  }

  // -- IDEAL eventstuffv3 
  if (string::npos != mode.find("eventstuffv3") && string::npos != mode.find("ideal")) {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m eventstuffv3-ideal -f filename" << endl;
      return 0;
    }
    writer.writeEventStuffV3IdealInput(filename, mode);
    return 0;
  }

   // -- single eventstuffv3 
   if (string::npos != mode.find("eventstuffv3")) {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m eventstuffv3 -f filename" << endl;
      return 0;
    }
    cout << "== cdbRunPayloadWriter::main> writing eventstuffv3 payloads" << endl;
    cout << "   uri: " << uri << endl;
    cout << "   tagname: " << tagname << endl;
    cout << "   filename: " << filename << endl;
    cout << "   annotation: " << annotation << endl;
    cout << "   iov: " << iov << endl;
    writer.writeEventStuffV3Payloads(uri+"/payloads/", tagname, filename, annotation, iov);
    return 0;
  }



  // -- IDEAL tiletimecalibration 
  if (string::npos != mode.find("tiletimecalibration") && string::npos != mode.find("ideal")) {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m tiletimecalibration-ideal -f filename [-t filterMode]" << endl;
      return 0;
    }
    string filter = (tagname != "unset") ? tagname : string("ideal");
    writer.writeTileTimeCalibrationIdealInput(filename, filter);
    return 0;
  }

  // -- IDEAL quality inputs (chip / fibre / tile lists with perfect status)
  if (mode == "pixelqualitylmv2-ideal") {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m pixelqualitylmv2-ideal -f filename [-t filterMode]" << endl;
      return 0;
    }
    string filter = (tagname != "unset") ? tagname : string("ideal");
    writer.writePixelQualityLMV2IdealInput(filename, filter);
    return 0;
  }

  if (mode == "fibrequalityv2-ideal") {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m fibrequalityv2-ideal -f filename [-t filterMode]" << endl;
      return 0;
    }
    string filter = (tagname != "unset") ? tagname : string("ideal");
    writer.writeFibreQualityV2IdealInput(filename, filter);
    return 0;
  }
  if (mode == "fibrequality-ideal") {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m fibrequality-ideal -f filename [-t filterMode]" << endl;
      return 0;
    }
    string filter = (tagname != "unset") ? tagname : string("ideal");
    writer.writeFibreQualityIdealInput(filename, filter);
    return 0;
  }
  if (mode == "tilequality-ideal") {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m tilequality-ideal -f filename [-t filterMode]" << endl;
      return 0;
    }
    string filter = (tagname != "unset") ? tagname : string("ideal");
    writer.writeTileQualityIdealInput(filename, filter);
    return 0;
  }


  // -- IDEAL detsetupv1
  if (mode == "detsetupv1-ideal") {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m detsetupv1-ideal -f filename [-t filterMode]" << endl;
      return 0;
    }
    writer.writeDetSetupV1IdealInput(filename, annotation);
    return 0;
  }

  // -- IDEAL cablingmap
  if (mode == "cablingmap-ideal") {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m cablingmap-ideal -f filename [-t filterMode]" << endl;
      return 0;
    }
    writer.writeCablingMapIdealInput(filename, annotation);
    return 0;
  }

  // -- cablingmap with the 2026 sensor-id swap
  if (mode == "cablingmap-2026swap") {
    if (filename == "unset") {
      cout << "Error: filename is unset" << endl;
      cout << "Usage: cdbRunPayloadWriter -m cablingmap-2026swap -f filename -t tag [-p payloaddir] [-a annotation] [-i iov]" << endl;
      return 0;
    }
    cout << "== cdbRunPayloadWriter::main> writing cablingmap 2026 swap payload" << endl;
    cout << "   payloaddir: " << payloaddir << endl;
    cout << "   tagname: " << tagname << endl;
    cout << "   filename: " << filename << endl;
    cout << "   annotation: " << annotation << endl;
    cout << "   iov: " << iov << endl;
    writer.writeCablingMapPayload2026Swap(payloaddir, tagname, filename, annotation, iov);
    return 0;
  }

  // -- default case: run the main function of cdbPayloadWriter
  writer.run(argc, argv);
  return 0;

}