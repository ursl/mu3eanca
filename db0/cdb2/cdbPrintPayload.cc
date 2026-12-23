#include <iostream>
#include <cstring>

#include "calAbs.hh"
#include "calPixelQualityLM.hh"
#include "calPixelQualityLMV2.hh"
#include "cdbRest.hh"
#include "Mu3eCalFactory.hh"

using namespace std;

// ----------------------------------------------------------------------
static void printPayloadCommon(calAbs *c, const string& hash, int verbose) {
  const payload& pl = c->getPayload(hash);
  cout << "hash:    " << pl.fHash << endl;
  cout << "comment: " << pl.fComment << endl;
  cout << "schema:  " << pl.fSchema << endl;
  cout << "date:    " << pl.fDate << endl;
  c->printBLOB(pl.fBLOB, verbose);
}

// ----------------------------------------------------------------------
static void printPixelQualityLMV2Stats(calPixelQualityLMV2 *cpq) {
  cpq->resetIterator();
  uint32_t id;
  int nGoodLinks(0), nMaskedLinks(0), nDeadLinks(0), nStatus4Links(0), nStatus5Links(0);
  int nChips(0), nBadColumns(0), nNoisyPixels(0), nGoodPixels(0), nDeadPixels(0);
  int nSuspectPixels(0);
  while (cpq->getNextID(id)) {
    nChips++;
    for (int icol = 0; icol < 256; icol++) {
      if (cpq->getColStatus(id, icol) != calPixelQualityLM::Good) nBadColumns++;
    }
    double lvdsOverflowRate = cpq->getLVDSOverflowRate(id);
    for (int ilink = 0; ilink < cpq->getNLinks(id); ++ilink) {
      if (cpq->getLinkStatus(id, ilink) == calPixelQualityLM::Good) nGoodLinks++;
      if (cpq->getLinkStatus(id, ilink) == calPixelQualityLM::Masked) nMaskedLinks++;
      if (cpq->isLinkDead(id, ilink)) nDeadLinks++;
      if (cpq->getLinkStatus(id, ilink) == calPixelQualityLM::LVDSErrorLink) nStatus4Links++;
      if (cpq->getLinkStatus(id, ilink) == calPixelQualityLM::LVDSErrorOtherLink) nStatus5Links++;
    }
    nNoisyPixels += cpq->getNpixWithStatus(id, calPixelQualityLM::Noisy);
    nGoodPixels += cpq->getNpixWithStatus(id, calPixelQualityLM::Good);
    nDeadPixels += cpq->getNpixWithStatus(id, calPixelQualityLM::NoHits, true);
    nSuspectPixels += cpq->getNpixWithStatus(id, calPixelQualityLM::Suspect, true);
    if (lvdsOverflowRate > 0.) cout << "chipID: " << id << " LVDS overflow rate: " << lvdsOverflowRate << endl;
  }
  cout << "nChips: " << nChips << " nGoodLinks: " << nGoodLinks << " nMaskedLinks: " << nMaskedLinks
       << " nDeadLinks: " << nDeadLinks << " nStatus4Links: " << nStatus4Links << " nStatus5Links: " << nStatus5Links
       << " nBadColumns: " << nBadColumns 
       << " nGoodPixels: " << nGoodPixels << " nNoisyPixels: " << nNoisyPixels 
       << " nDeadPixels: " << nDeadPixels << " nSuspectPixels: " << nSuspectPixels << endl;
}

// ----------------------------------------------------------------------
static string tagFromHash(const string& hash) {
  string tag = hash;
  if (tag.find("tag_") == 0) tag = tag.substr(4);
  size_t iov = tag.rfind("_iov_");
  if (iov != string::npos) tag = tag.substr(0, iov);
  return tag;
}

// ----------------------------------------------------------------------
// cdbPrintPayload /path/to/payload
// cdbPrintPayload --uri URI --hash HASH
// cdbPrintPayload --uri http://localhost:5050/cdb --hash tag_pixelqualitylmv2_datav9.0=2026V0_iov_23752
// ----------------------------------------------------------------------

int main(int argc, const char* argv[]) {
  string filename(""), pdir(""), hash(""), uri("");
  int verbose(10000);

  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "-v") && i + 1 < argc) verbose = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--uri") && i + 1 < argc) uri = argv[++i];
    else if (!strcmp(argv[i], "--hash") && i + 1 < argc) hash = argv[++i];
  }

  calAbs *c(0);
  cdbRest *db(0);

  if (!uri.empty() || !hash.empty()) {
    if (uri.empty() || hash.empty()) {
      cout << "usage: cdbPrintPayload --uri URI --hash HASH" << endl;
      cout << "   or: cdbPrintPayload /path/to/payload" << endl;
      return 0;
    }
    if (uri.find("http://") != 0 && uri.find("https://") != 0) {
      cout << "cdbPrintPayload> --uri needs an http(s) REST URL" << endl;
      return 1;
    }
    cout << "uri ->" << uri << "<-" << endl
         << "hash ->" << hash << "<-" << endl;
    db = new cdbRest(uri, 0);
    string tag = tagFromHash(hash);
    c = Mu3eCalFactory::instance()->createClassWithDB(tag, tag, db);
    if (!c) {
      cout << "unknown payload type" << endl;
      delete db;
      return 0;
    }
    payload pl = db->getPayload(hash);
    if (pl.fHash != hash || pl.fBLOB.empty()) {
      cout << "payload not found: " << hash << endl;
      if (!pl.fComment.empty()) cout << pl.fComment << endl;
      delete c;
      delete db;
      return 1;
    }
    c->insertPayload(hash, pl);
  } else {
    if (argc < 2) {
      cout << "provide a payload file" << endl;
      cout << "   or: cdbPrintPayload --uri URI --hash HASH" << endl;
      return 0;
    }
    filename = argv[argc-1];

    pdir = filename.substr(0, filename.find_last_of("/")+1);
    if (pdir.empty()) pdir = "./";
    hash = filename.substr(filename.find_last_of("/")+1);
    cout << "payload ->" << filename << "<-" << endl
         << "dir ->" << pdir << "<-" << endl
         << "hash ->" << hash << "<-" << endl;

    c = Mu3eCalFactory::instance()->createClassFromFile(hash, pdir);
    if (!c) {
      cout << "unknown payload type or file not found" << endl;
      return 0;
    }
    if (c->getError().compare(0, 6, "Error:") == 0) {
      cout << c->getError() << endl;
      delete c;
      return 1;
    }
  }

  printPayloadCommon(c, hash, verbose);

  calPixelQualityLMV2 *cpq2 = dynamic_cast<calPixelQualityLMV2*>(c);
  if (cpq2) {
    printPixelQualityLMV2Stats(cpq2);
  }
  delete c;
  delete db;
  return 0;
}
