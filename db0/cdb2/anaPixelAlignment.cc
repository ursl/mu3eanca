#include <Rtypes.h>
#include <TAttMarker.h>
#include <TVector3.h>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <set>
#include <cmath>
#include <TFile.h>
#include <TTree.h>
#include <TF1.h>
#include <TCanvas.h>
#include <TStyle.h>
#include <TColor.h>
#include <TLatex.h>
#include <TH1.h>
#include <TH2.h>
#include <TLine.h>
#include <string.h>
#include <unordered_map>
#include <sstream>

#include "cdbRest.hh"
#include "cdbJSON.hh"
#include "runRecord.hh"


#include "Mu3eConditions.hh"
#include "Mu3eCalFactory.hh"
#include "calPixelAlignment.hh"
#include "calCablingMap.hh"

#include "util.hh" 
#include "mu3ePlotUtils.hh"

using namespace std;


mu3ePlotUtils gpu;
// ----------------------------------------------------------------------
// anaPixelPixelAlignment 
// ----------------
//
// Visualize pixelalignment and cablingMap
//
// ----------------------------------------------------------------------

// tag_pixelalignment_mcrealisticv8.1=2026V0_iov_1 -> pixelalignment_mcrealisticv8.1=2026V0_iov_1
string prefixFromHash(string hash) {
  if (hash.compare(0, 4, "tag_") == 0) hash.erase(0, 4);
  return hash;
}

void plotPositions(calPixelAlignment *pPA, string prefix);

// ----------------------------------------------------------------------
int main(int argc, char *argv[]) {

  // -- command line arguments
  string filename("anaPixelAlignment.root");
  string gt("datav8.1=2026V0");
  string db("/Users/ursl/data/mu3e/test-cdb");
  string payloadFile("");
  int verbose(0);
  int runnumber(1);
  for (int i = 0; i < argc; i++) {
    if (!strcmp(argv[i], "-db"))    {db = argv[++i];}  
    if (!strcmp(argv[i], "-g"))     {gt = argv[++i];}
    if (!strcmp(argv[i], "-p"))     {payloadFile = argv[++i];}
    if (!strcmp(argv[i], "-r"))     {runnumber = atoi(argv[++i]);}
    if (!strcmp(argv[i], "-v"))     {verbose = 1;}
  }

  // -- a payload file is read on its own; the GT and pixel-quality lookup are skipped
  if (!payloadFile.empty()) {
    string::size_type slash = payloadFile.find_last_of('/');
    string pdir = (slash == string::npos) ? string("./") : payloadFile.substr(0, slash + 1);
    string hash = (slash == string::npos) ? payloadFile : payloadFile.substr(slash + 1);
    cout << "Reading payload " << payloadFile << endl;
    Mu3eCalFactory::instance()->setVerbosity(verbose);
    calAbs *c = Mu3eCalFactory::instance()->createClassFromFile(hash, pdir);
    calPixelAlignment *pPA = dynamic_cast<calPixelAlignment*>(c);
    if (!pPA) {
      cout << "ERROR: " << payloadFile << " is not a pixelalignment payload" << endl;
      return 1;
    }
    if (pPA->getError().compare(0, 6, "Error:") == 0) {
      cout << pPA->getError() << endl;
      return 1;
    }
    pPA->setVerbosity(verbose);
    plotPositions(pPA, prefixFromHash(hash));
    return 0;
  }

  cdbAbs *pDB(0);
  if (string::npos != db.find("rest") || string::npos != db.find("http://")) {
    string ms("http://mu3edb0.psi.ch/cdb");
    pDB = new cdbRest(ms, verbose);
  } else {
    // -- hope for the best that this is a JSON directory
    cout << "Using JSON directory: " << db << endl;
    pDB = new cdbJSON(db, verbose);
  }

  // -- initialize the conditions
  Mu3eConditions *pDC = Mu3eConditions::instance(gt, pDB);
  pDC->setVerbosity(verbose);
  cout << "Run number: " << runnumber << endl;
  pDC->setRunNumber(runnumber);
  vector<string> vTags = pDC->getTags();
  // -- keep the definition of the run ranges from the CDB
  vector<int> vIoV;
  bool foundPQ(false);
  for (auto it: vTags) {
    if (string::npos != it.find("pixelqualitylm_")) {
      foundPQ = true;
      vIoV = pDC->getIOVs(it);
      cout << "Tag " << it << " has " << vIoV.size() << " IOVs: ";
      for (auto itIoV: vIoV)  cout << itIoV << " ";
      cout << endl;
    }
  }
  if (!foundPQ) {
    cout << "ERROR: no pixel quality data found" << endl;
    return 0;
  }


  // ---------------------------------------------------------------------------------------------------
  // -- Proper start of analysis of payloads
  // ---------------------------------------------------------------------------------------------------

  // -- get pixel alignment
  calPixelAlignment *pPA = (calPixelAlignment*)pDC->getCalibration("pixelalignment_");
  if (pPA) {
    cout << "pixelalignment_ found" << endl;
    pPA->setVerbosity(verbose);
  } else {
    cout << "pixelalignment_ not found" << endl;
    return 0;
  }
  // -- get cabling map
  calCablingMap *pCM = (calCablingMap*)pDC->getCalibration("cablingmap_");
  if (pCM) {
    cout << "cablingmap_ found" << endl;
    pCM->setVerbosity(verbose);
  } else {
    cout << "cablingmap_ not found" << endl;
    return 0;
  }


  plotPositions(pPA, prefixFromHash(pPA->getHash()));


}

// ----------------------------------------------------------------------
void plotPositions(calPixelAlignment *pPA, string prefix) {
  TH2D *h2L1  = new TH2D("h2L1",  "L1 positions (specbook natural language addressing)", 6, 1., 6.+1., 8, 1, 8+1);
  TH2D *h2L1f = new TH2D("h2L1f", "L1 positions ", 6, -63., 63., 200, -3.15, 3.15);
  TH2D *h2L2  = new TH2D("h2L2",  "L2 positions (specbook natural language addressing)", 6, 1., 6.+1., 10, 1, 10+1);
  TH2D *h2L2f = new TH2D("h2L2f", "L2 positions ", 6, -63., 63., 200, -3.15, 3.15);
  TH2D *h2L3  = new TH2D("h2L3",  "L3 positions (specbook natural language addressing)", 17, 1., 17.+1., 24, 1, 24+1);
  TH2D *h2L3f = new TH2D("h2L3f", "L3 positions ", 17, -176., 176., 800, -3.15, 3.15);

  // -- Layer 1
  h2L1->GetXaxis()->SetTitle("z (specbook)");
  h2L1->GetYaxis()->SetTitle("#phi (specbook)");
  for (int i = 1; i <= h2L1->GetXaxis()->GetNbins(); i++) {
    h2L1->GetXaxis()->SetBinLabel(i, Form("%d", i));
  }
  for (int i = 1; i <= h2L1->GetYaxis()->GetNbins(); i++) {
    h2L1->GetYaxis()->SetBinLabel(i, Form("%d", i));
  }
  h2L1f->GetXaxis()->SetTitle("z [mm]");
  h2L1f->GetYaxis()->SetTitle("#phi [rad]");

  // -- Layer 2
  h2L2->GetXaxis()->SetTitle("z (specbook)");
  h2L2->GetYaxis()->SetTitle("#phi (specbook)");
  for (int i = 1; i <= h2L2->GetXaxis()->GetNbins(); i++) {
    h2L2->GetXaxis()->SetBinLabel(i, Form("%d", i));
  }
  for (int i = 1; i <= h2L2->GetYaxis()->GetNbins(); i++) {
    h2L2->GetYaxis()->SetBinLabel(i, Form("%d", i));
  }
  h2L2f->GetXaxis()->SetTitle("z [mm]");
  h2L2f->GetYaxis()->SetTitle("#phi [rad]");

  // -- Layer 3
  h2L3->GetXaxis()->SetTitle("z (specbook)");
  h2L3->GetYaxis()->SetTitle("#phi (specbook)");
  for (int i = 1; i <= h2L3->GetXaxis()->GetNbins(); i++) {
    h2L3->GetXaxis()->SetBinLabel(i, Form("%d", i));
  }
  for (int i = 1; i <= h2L3->GetYaxis()->GetNbins(); i++) {
    h2L3->GetYaxis()->SetBinLabel(i, Form("%d", i));
  }
  h2L3f->GetXaxis()->SetTitle("z [mm]");
  h2L3f->GetYaxis()->SetTitle("#phi [rad]");

  // Negative tick length draws the marks outside the frame. The color
  // histograms are clones of these, so they keep the same axes.
  auto ticksOut = [](TH1* h) {
    h->GetXaxis()->SetTickLength(-0.01f);
    h->GetYaxis()->SetTickLength(-0.01f);
  };
  for (TH1* h : {h2L1, h2L1f, h2L2, h2L2f, h2L3, h2L3f}) ticksOut(h);

  // The physical maps have the tick marks outside, so the numeric labels
  // and the axis titles need to sit beyond them.
  auto labelsOut = [](TH1* h) {
    h->GetXaxis()->SetLabelOffset(0.01f);
    h->GetYaxis()->SetLabelOffset(0.01f);
    // The x title is centered so it sits under the numbers rather than on the
    // last one. The y title stays at the left, past the numeric labels.
    h->GetXaxis()->SetTitleOffset(1.2f);
    h->GetYaxis()->SetTitleOffset(1.2f);
  };
  for (TH1* h : {h2L1f, h2L2f, h2L3f}) labelsOut(h);

  // -- loop over all sensors
  uint32_t id;
  int station, layer, phi, z, iphi;

  struct lab { double z, phi; uint32_t id; };
  vector<lab> labsL1, labsL2, labsL3;

  // A row walk revisits the same phi bin. That is still one sensor.
  // A different sensor in that bin is the flat-ladder overlap: keep it as
  // kOverlap so the later id does not hide the earlier one.
  const double kOverlap = 1.e9;
  auto fillId = [](TH2D* h, int ix, int iy, uint32_t sid, double overlap) {
    double prev = h->GetBinContent(ix, iy);
    if (prev != 0. && prev != static_cast<double>(sid)) h->SetBinContent(ix, iy, overlap);
    else if (prev == 0.) h->SetBinContent(ix, iy, sid);
  };

  while (pPA->getNextID(id)) {
    gpu.chipIDSpecBook(id, station, layer, phi, z);
    cout << "Sensor " << id << " has alignment: " << pPA->vx(id) << ", " << pPA->vy(id) << ", " << pPA->vz(id) 
    << " station: " << gpu.station(id) 
    << " layer: " << gpu.layer(id) 
    << " ladder: " << gpu.ladder(id) 
    << " chip: " << gpu.chip(id)
    << " chipIndex: " << gpu.chipIndex(gpu.chip(id), gpu.layer(id))
    << " specbook -  S" << station << ", LAY" << layer << ", LDR" << phi << ", CHP" << z
    << endl;
    
    TVector3 v(pPA->vx(id), pPA->vy(id), pPA->vz(id));
    TVector3 col(pPA->colx(id), pPA->coly(id), pPA->colz(id));
    TVector3 row(pPA->rowx(id), pPA->rowy(id), pPA->rowz(id));

    if (layer == 1) {
      h2L1->SetBinContent(z, phi, id);
      for (int i = 0; i < pPA->nrow(id); i += 1) {
        TVector3 pix = v + static_cast<double>(i)* row + 100.*col;
        int ibinz = h2L1f->GetXaxis()->FindBin(pix.z());
        int ibinphi = h2L1f->GetYaxis()->FindBin(TMath::ATan2(pix.y(), pix.x()));
        fillId(h2L1f, ibinz, ibinphi, id, kOverlap);
      }

      // -- once per sensor, inside the layer == 1 block
      int imid = pPA->nrow(id) / 2;
      TVector3 mid = v + static_cast<double>(imid) * row + 100. * col;
      labsL1.push_back({mid.Z(), TMath::ATan2(mid.Y(), mid.X()), id});

    } else if (layer == 2) {
      h2L2->SetBinContent(z, phi, id);
      for (int i = 0; i < pPA->nrow(id); i += 1) {
        TVector3 pix = v + static_cast<double>(i)* row + 100.*col;
        int ibinz = h2L2f->GetXaxis()->FindBin(pix.z());
        int ibinphi = h2L2f->GetYaxis()->FindBin(TMath::ATan2(pix.y(), pix.x()));
        fillId(h2L2f, ibinz, ibinphi, id, kOverlap);
      }
      // -- once per sensor, inside the layer == 2 block
      int imid = pPA->nrow(id) / 2;
      TVector3 mid = v + static_cast<double>(imid) * row + 100. * col;
      labsL2.push_back({mid.Z(), TMath::ATan2(mid.Y(), mid.X()), id});
    } else if (layer == 3) {
      h2L3->SetBinContent(z, phi, id);
      for (int i = 0; i < pPA->nrow(id); i += 1) {
        TVector3 pix = v + static_cast<double>(i)* row + 100.*col;
        int ibinz = h2L3f->GetXaxis()->FindBin(pix.z());
        int ibinphi = h2L3f->GetYaxis()->FindBin(TMath::ATan2(pix.y(), pix.x()));
        fillId(h2L3f, ibinz, ibinphi, id, kOverlap);
      }
      // -- once per sensor, inside the layer == 3 block
      int imid = pPA->nrow(id) / 2;
      TVector3 mid = v + static_cast<double>(imid) * row + 100. * col;
      labsL3.push_back({mid.Z(), TMath::ATan2(mid.Y(), mid.X()), id});
    }
  }

  // One color per ladder. Ladders are ordered by their lowest sensor id:
  // that ladder is blue, the one with the highest sensor id is yellow.
  auto ladderKey = [](uint32_t sid) {
    return (gpu.station(sid) << 8) | gpu.ladder(sid);
  };
  auto ranksFor = [&](TH2D* hId) {
    map<int, uint32_t> minId;
    map<uint32_t, int> keyOf;
    for (int ix = 1; ix <= hId->GetNbinsX(); ++ix) {
      for (int iy = 1; iy <= hId->GetNbinsY(); ++iy) {
        auto sid = static_cast<uint32_t>(hId->GetBinContent(ix, iy));
        if (sid == 0) continue;
        int key = ladderKey(sid);
        keyOf[sid] = key;
        auto it = minId.find(key);
        if (it == minId.end() || sid < it->second) minId[key] = sid;
      }
    }
    vector<pair<uint32_t, int>> order;
    for (const auto& kv : minId) order.push_back({kv.second, kv.first});
    sort(order.begin(), order.end());
    map<int, int> rankOf;
    for (int i = 0; i < static_cast<int>(order.size()); ++i) rankOf[order[i].second] = i + 1;
    map<uint32_t, int> idRank;
    for (const auto& kv : keyOf) idRank[kv.first] = rankOf[kv.second];
    return idRank;
  };
  auto colorCopy = [&](TH2D* hId, const map<uint32_t, int>& idRank, const char* name) {
    int n = 0;
    for (const auto& kv : idRank) if (kv.second > n) n = kv.second;
    auto* h = static_cast<TH2D*>(hId->Clone(name));
    for (int ix = 1; ix <= h->GetNbinsX(); ++ix) {
      for (int iy = 1; iy <= h->GetNbinsY(); ++iy) {
        double c = h->GetBinContent(ix, iy);
        if (c == 0.) continue;
        if (c == kOverlap) {
          h->SetBinContent(ix, iy, n + 1);
          continue;
        }
        h->SetBinContent(ix, iy, idRank.at(static_cast<uint32_t>(c)));
      }
    }
    // Rank n+1 is the overlap level. Both panels of a layer share this range.
    h->SetMinimum(0.5);
    h->SetMaximum(n + 1.5);
    return h;
  };

  // n ladder colors. A straight blue-to-yellow blend keeps one hue and
  // only fades toward gray, so the many L3 blues look the same. Hue runs
  // blue -> cyan -> green -> yellow, and neighbors also differ in
  // brightness. White stays the overlap level.
  auto blueToYellow = [](int n) {
    if (n < 1) n = 1;
    vector<int> colors(n + 1);
    for (int i = 0; i < n; ++i) {
      float t = (n == 1) ? 0.f : float(i) / float(n - 1);
      float hue = 240.f - 180.f * t;
      float sat = 0.78f + 0.17f * float(i % 2);
      float val = 0.68f + 0.27f * t + 0.14f * float(i % 2);
      if (val > 1.f) val = 1.f;
      float r, g, b;
      TColor::HSV2RGB(hue, sat, val, r, g, b);
      colors[i] = TColor::GetColor(r, g, b);
    }
    colors[n] = TColor::GetColor(1.f, 1.f, 1.f);
    gStyle->SetPalette(n + 1, colors.data());
    gStyle->SetNumberContours(n + 1);
  };

  auto rankL1 = ranksFor(h2L1);
  auto rankL2 = ranksFor(h2L2);
  auto rankL3 = ranksFor(h2L3);
  TH2D* h2L1c  = colorCopy(h2L1,  rankL1, "h2L1c");
  TH2D* h2L1fc = colorCopy(h2L1f, rankL1, "h2L1fc");
  TH2D* h2L2c  = colorCopy(h2L2,  rankL2, "h2L2c");
  TH2D* h2L2fc = colorCopy(h2L2f, rankL2, "h2L2fc");
  TH2D* h2L3c  = colorCopy(h2L3,  rankL3, "h2L3c");
  TH2D* h2L3fc = colorCopy(h2L3f, rankL3, "h2L3fc");

  TCanvas *c1 = new TCanvas("c1", "c1", 1200, 800);
  gStyle->SetOptStat(0);
  c1->Divide(2, 1);
  c1->cd(1);
  blueToYellow(static_cast<int>(std::lround(h2L1c->GetMaximum() - 1.5)));
  h2L1c->Draw("col");
  h2L1->SetMarkerColor(kBlack);
  h2L1->Draw("text same");
  c1->cd(2);
  gPad->SetLeftMargin(0.14);
  gPad->SetBottomMargin(0.14);
  h2L1fc->Draw("col");
  for (const auto& L : labsL1) {
    auto* t = new TLatex(L.z, L.phi, Form("%u", L.id));
    t->SetTextAlign(22);   // centered on that point
    t->SetTextFont(42);
    t->SetTextSize(0.02);
    t->Draw();
  }

  TLatex *sideBanner = new TLatex();
  sideBanner->SetTextAngle(90.);
  sideBanner->SetTextSize(0.03);
  sideBanner->SetTextColor(kBlack);
  sideBanner->SetTextFont(42);

  sideBanner->DrawLatexNDC(0.95, 0.2, prefix.c_str());
  c1->SaveAs((prefix + "_h2L1.pdf").c_str());

  c1->Clear();
  c1->Divide(2, 1);
  c1->cd(1);
  blueToYellow(static_cast<int>(std::lround(h2L2c->GetMaximum() - 1.5)));
  h2L2c->Draw("col");
  h2L2->SetMarkerColor(kBlack);
  h2L2->Draw("text same");
  c1->cd(2);
  gPad->SetLeftMargin(0.14);
  gPad->SetBottomMargin(0.14);
  h2L2fc->Draw("col");
  for (const auto& L : labsL2) {
    auto* t = new TLatex(L.z, L.phi, Form("%u", L.id));
    t->SetTextAlign(22);   // centered on that point
    t->SetTextFont(42);
    t->SetTextSize(0.02);
    t->Draw();
  }
  sideBanner->DrawLatexNDC(0.95, 0.2, prefix.c_str());
  c1->SaveAs((prefix + "_h2L2.pdf").c_str());

  c1->Clear();
  c1->Divide(2, 1);
  c1->cd(1);
  blueToYellow(static_cast<int>(std::lround(h2L3c->GetMaximum() - 1.5)));
  h2L3c->Draw("col");
  h2L3->SetMarkerColor(kBlack);
  h2L3->Draw("text same");
  c1->cd(2);
  gPad->SetLeftMargin(0.14);
  gPad->SetBottomMargin(0.14);
  h2L3fc->Draw("col");
  for (const auto& L : labsL3) {
    auto* t = new TLatex(L.z, L.phi, Form("%u", L.id));
    t->SetTextAlign(22);   // centered on that point
    t->SetTextFont(42);
    t->SetTextSize(0.014);
    t->Draw();
  }
  sideBanner->DrawLatexNDC(0.95, 0.2, prefix.c_str());
  c1->SaveAs((prefix + "_h2L3.pdf").c_str());
}

