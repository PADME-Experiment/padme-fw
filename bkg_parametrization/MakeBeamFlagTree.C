// MakeBeamFlagTree.C
//
// Converts the concatenated beamline txt output into the BeamFlag tree (tree only, no
// histograms or canvases). Derived from /data9Vd1/padme/dimeco/MakeBeamFlagTree_newinput.C.
//
// Input columns:
//   without collimator (15): NFlag p PX PY PZ theta phi x y z event trackid
//                            lossBrem losseIoni lossPulsed
//   with collimator    (19): ... lossPulsed flagCollimator lossCollimator pdg origin
//   (pdg and origin are written to the tree only in the collimator format)
//
// collimMode:  1 = file has the collimator columns
//              0 = file has no collimator columns
//             -1 = decide from the number of columns of the first data line (default)
//
// Usage:
//   root -l -b -q 'MakeBeamFlagTree.C("in.txt", "out.root", -1)'

#include <TFile.h>
#include <TTree.h>
#include <TString.h>

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

int MakeBeamFlagTree(const char* inputFile, const char* outputFile, int collimMode = -1)
{
   const size_t kNoColl = 15, kColl = 19;

   std::ifstream input(inputFile);
   if (!input.is_open()) {
      std::cerr << "ERROR: cannot open input file: " << inputFile << std::endl;
      return 1;
   }

   Int_t NFlag, event, trackid, pdg = 0, origin = 0, flagCollimator = 0;
   Double_t p, PX, PY, PZ, theta, phi, x, y, z, lossBrem, losseIoni, lossPulsed, lossCollimator = 0;

   TFile* fout = TFile::Open(outputFile, "RECREATE");
   if (!fout || fout->IsZombie()) {
      std::cerr << "ERROR: cannot create ROOT file: " << outputFile << std::endl;
      return 1;
   }

   TTree* tree = new TTree("BeamFlag", "Beam Flag Hits");
   tree->Branch("NFlag",      &NFlag,      "NFlag/I");
   tree->Branch("p",          &p,          "p/D");
   tree->Branch("PX",         &PX,         "PX/D");
   tree->Branch("PY",         &PY,         "PY/D");
   tree->Branch("PZ",         &PZ,         "PZ/D");
   tree->Branch("theta",      &theta,      "theta/D");
   tree->Branch("phi",        &phi,        "phi/D");
   tree->Branch("x",          &x,          "x/D");
   tree->Branch("y",          &y,          "y/D");
   tree->Branch("z",          &z,          "z/D");
   tree->Branch("event",      &event,      "event/I");
   tree->Branch("trackid",    &trackid,    "trackid/I");
   tree->Branch("lossBrem",   &lossBrem,   "lossBrem/D");
   tree->Branch("losseIoni",  &losseIoni,  "losseIoni/D");
   tree->Branch("lossPulsed", &lossPulsed, "lossPulsed/D");
   bool branchesDone = false;

   Long64_t nEntries = 0, nBad = 0;
   std::string line;
   std::vector<double> v;
   v.reserve(kColl);
   while (std::getline(input, line)) {
      std::istringstream ss(line);
      v.clear();
      double d;
      while (ss >> d) v.push_back(d);
      if (v.empty()) continue;   // blank line
      if (!ss.eof()) { ++nBad; continue; }   // non-numeric content (e.g. a header)

      if (collimMode < 0) {
         if (v.size() == kColl) collimMode = 1;
         else if (v.size() == kNoColl) collimMode = 0;
         else {
            std::cerr << "ERROR: first data line has " << v.size() << " columns, expected "
                      << kNoColl << " or " << kColl << std::endl;
            fout->Close();
            return 1;
         }
         std::cout << "Collimator columns: " << (collimMode ? "yes" : "no") << std::endl;
      }
      if (!branchesDone) {
         if (collimMode == 1) {
            tree->Branch("flagCollimator", &flagCollimator, "flagCollimator/I");
            tree->Branch("lossCollimator", &lossCollimator, "lossCollimator/D");
            tree->Branch("pdg",            &pdg,            "pdg/I");
            tree->Branch("origin",         &origin,         "origin/I");
         }
         branchesDone = true;
      }
      const size_t nExp = collimMode ? kColl : kNoColl;
      if (v.size() != nExp) { ++nBad; continue; }

      size_t i = 0;
      NFlag = (Int_t)v[i++]; p = v[i++]; PX = v[i++]; PY = v[i++]; PZ = v[i++];
      theta = v[i++]; phi = v[i++]; x = v[i++]; y = v[i++]; z = v[i++];
      event = (Int_t)v[i++]; trackid = (Int_t)v[i++];
      lossBrem = v[i++]; losseIoni = v[i++]; lossPulsed = v[i++];
      if (collimMode) {
         flagCollimator = (Int_t)v[i++]; lossCollimator = v[i++];
         pdg = (Int_t)v[i++]; origin = (Int_t)v[i++];
      }

      if (NFlag == 10) x = -(x - 5);   // same convention as MakeBeamFlagTree_newinput.C
      tree->Fill();
      ++nEntries;
   }
   input.close();

   fout->cd();
   tree->Write();
   fout->Close();

   std::cout << "Read " << nEntries << " entries from " << inputFile << std::endl;
   if (nBad) std::cout << "WARNING: skipped " << nBad << " malformed lines" << std::endl;
   std::cout << "Created ROOT file: " << outputFile << std::endl;
   return nEntries > 0 ? 0 : 2;
}
