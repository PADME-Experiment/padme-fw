// BeamBkgSampler.h
//
// Stand-alone (no ROOT, header only) generator of the beam background components
// (brem, eIoni, pulsed/triangles) parametrized by analyzeBkgComponents.C.
//
// Model of each component: a smooth 5D density in v = (x, y, tx, ty, p),
// tx = PX/p, ty = PY/p, written as a mixture of N Gaussian kernels (one per data
// event): kernel i has centre c_i and covariance C_i = L_i L_i^T, where C_i is the
// local covariance of its k nearest neighbours (times a bandwidth factor). Kernels
// therefore follow the local structure (thin lines, branches, triangle edges) and
// are wide where the data are sparse (diffuse tails). The density is cut to the
// box [lo, hi] spanned by the data (e.g. p never above the beam momentum).
// Generated events are new points of the continuous density, not copies of the data.
//
// Usage (e.g. in a Geant4 primary generator):
//   #include "BeamBkgSampler.h"
//   BeamBkgSampler bkg;
//   bkg.Load("bkgParam_E278.33MeV_flag3.txt");
//   int ib = bkg.Index("brem");                     // "brem", "eIoni", "pulsed"
//   double x, y, px, py, pz;                        // mm, MeV/c
//   bkg.Generate(ib, []{ return G4UniformRand(); }, x, y, px, py, pz);
//   // or all components with their relative abundances:
//   int ic = bkg.GenerateAny([]{ return G4UniformRand(); }, x, y, px, py, pz);
//   // bkg.Fraction(i): fraction of all beam particles (at this flag) in component i
//
// Normalization of the components: by default (mode "data") Fraction(i) is the
// fraction measured in the input file. It can be set from outside, independently for
// each component, with a config file (after Load):
//   bkg.LoadNormalization("bkgNorm.cfg");
// or from code:  bkg.SetFraction("brem", 1e-3);  bkg.ScaleFraction("eIoni", 2.);
// Config file format ('#' starts a comment):
//   mode custom            # data | custom | scale
//   brem    1.5e-3         # custom: fraction of all beam particles at this flag
//   eIoni   2.5e-4         # scale : factor multiplying the measured fraction
//   pulsed  0              # 0 switches the component off (custom or scale)
// Components not listed keep their measured fraction. Fraction(i) and GenerateAny()
// use the active normalization; DataFraction(i) always returns the measured one.

#ifndef BEAMBKGSAMPLER_H
#define BEAMBKGSAMPLER_H

#include <string>
#include <vector>
#include <array>
#include <fstream>
#include <sstream>
#include <cmath>
#include <algorithm>
#include <iostream>

class BeamBkgSampler {
public:
   static const int kD = 5;   // x, y, tx, ty, p

   struct Component {
      std::string name, selection;
      double nev = 0, frac = 0;          // frac: active normalization
      double fracData = 0;               // measured in the input file
      double lo[kD] = {}, hi[kD] = {};
      std::vector<std::array<double, kD>> c;        // kernel centres
      std::vector<std::array<double, 15>> L;        // Cholesky factors, row-wise lower triangle
   };

   bool Load(const std::string& fname)
   {
      std::ifstream in(fname);
      if (!in) { std::cerr << "BeamBkgSampler: cannot open " << fname << std::endl; return false; }
      fComp.clear();
      Component* cp = nullptr;
      std::string line;
      while (std::getline(in, line)) {
         auto h = line.find('#');
         if (h != std::string::npos) line.erase(h);
         std::istringstream ls(line);
         std::string key;
         if (!(ls >> key)) continue;
         if      (key == "BEAMBKG")   continue;
         else if (key == "energy")    ls >> fEnergy;
         else if (key == "flag")      ls >> fFlag;
         else if (key == "z")         ls >> fZ;
         else if (key == "ntotal")    ls >> fNTotal;
         else if (key == "ncomponents") continue;
         else if (key == "component") { fComp.emplace_back(); cp = &fComp.back(); ls >> cp->name; }
         else if (!cp) { std::cerr << "BeamBkgSampler: unexpected '" << key << "'" << std::endl; return false; }
         else if (key == "selection") { std::getline(ls >> std::ws, cp->selection); }
         else if (key == "nevents")   ls >> cp->nev;
         else if (key == "fraction")  ls >> cp->frac;
         else if (key == "lo")        { for (int d = 0; d < kD; ++d) ls >> cp->lo[d]; }
         else if (key == "hi")        { for (int d = 0; d < kD; ++d) ls >> cp->hi[d]; }
         else if (key == "kernels") {
            int n; ls >> n;
            cp->c.resize(n); cp->L.resize(n);
            for (int i = 0; i < n; ++i) {
               if (!std::getline(in, line)) { std::cerr << "BeamBkgSampler: truncated kernels" << std::endl; return false; }
               std::istringstream ks(line);
               for (int d = 0; d < kD; ++d) ks >> cp->c[i][d];
               for (int k = 0; k < 15; ++k) ks >> cp->L[i][k];
               if (ks.fail()) { std::cerr << "BeamBkgSampler: bad kernel line " << i << std::endl; return false; }
            }
         }
         else if (key == "endcomponent") cp = nullptr;
         else { std::cerr << "BeamBkgSampler: unknown key '" << key << "'" << std::endl; return false; }
         if (ls.fail() && key != "selection") { std::cerr << "BeamBkgSampler: parse error near '" << key << "'" << std::endl; return false; }
      }
      if (fComp.empty()) { std::cerr << "BeamBkgSampler: no components in " << fname << std::endl; return false; }
      for (auto& c : fComp) {
         if (c.c.empty()) { std::cerr << "BeamBkgSampler: component " << c.name << " has no kernels" << std::endl; return false; }
         c.fracData = c.frac;
      }
      fMode = "data";
      return true;
   }

   // ---- normalization set from outside -------------------------------------
   bool LoadNormalization(const std::string& fname)
   {
      if (fComp.empty()) { std::cerr << "BeamBkgSampler: call Load() before LoadNormalization()" << std::endl; return false; }
      std::ifstream in(fname);
      if (!in) { std::cerr << "BeamBkgSampler: cannot open " << fname << std::endl; return false; }
      std::string mode = "data", line;
      std::vector<std::pair<std::string, double>> vals;
      while (std::getline(in, line)) {
         auto h = line.find('#');
         if (h != std::string::npos) line.erase(h);
         std::istringstream ls(line);
         std::string key;
         if (!(ls >> key)) continue;
         if (key == "mode") { ls >> mode; continue; }
         double v;
         if (!(ls >> v) || v < 0) { std::cerr << "BeamBkgSampler: bad line in " << fname << ": " << line << std::endl; return false; }
         if (Index(key) < 0) { std::cerr << "BeamBkgSampler: unknown component '" << key << "' in " << fname << std::endl; return false; }
         vals.push_back({key, v});
      }
      if (mode != "data" && mode != "custom" && mode != "scale") {
         std::cerr << "BeamBkgSampler: mode must be data, custom or scale (got '" << mode << "')" << std::endl;
         return false;
      }
      ResetFractions();
      fMode = mode;
      if (mode == "data") {
         if (!vals.empty()) std::cerr << "BeamBkgSampler: mode data, per-component values in " << fname << " ignored" << std::endl;
         return true;
      }
      for (auto& [name, v] : vals) {
         if (mode == "custom") SetFraction(name, v);
         else                  ScaleFraction(name, v);
      }
      fMode = mode;   // Set/ScaleFraction mark it "custom"
      return true;
   }
   void SetFraction(const std::string& name, double f)   { int i = Index(name); if (i >= 0) { fComp[i].frac = f; fMode = "custom"; } else std::cerr << "BeamBkgSampler: unknown component " << name << std::endl; }
   void ScaleFraction(const std::string& name, double s) { int i = Index(name); if (i >= 0) { fComp[i].frac = s * fComp[i].fracData; fMode = "custom"; } else std::cerr << "BeamBkgSampler: unknown component " << name << std::endl; }
   void ResetFractions() { for (auto& c : fComp) c.frac = c.fracData; fMode = "data"; }
   const std::string& NormalizationMode() const { return fMode; }
   void PrintNormalization(std::ostream& os = std::cout) const
   {
      os << "BeamBkgSampler E = " << fEnergy << " MeV, normalization mode: " << fMode << "\n";
      for (auto& c : fComp)
         os << "  " << c.name << ": fraction " << c.frac << "  (data " << c.fracData << ")" << (c.frac == 0 ? "  OFF" : "") << "\n";
   }

   int NComponents() const { return fComp.size(); }
   const Component& Get(int i) const { return fComp[i]; }
   int Index(const std::string& name) const
   {
      for (size_t i = 0; i < fComp.size(); ++i) if (fComp[i].name == name) return i;
      return -1;
   }
   double Fraction(int i) const { return fComp[i].frac; }          // active normalization
   double DataFraction(int i) const { return fComp[i].fracData; }  // measured in the input file
   double TotalFraction() const { double f = 0; for (auto& c : fComp) f += c.frac; return f; }
   double Energy() const { return fEnergy; }
   int    Flag()   const { return fFlag; }
   double Z()      const { return fZ; }        // z of the plane where the events were sampled [mm]
   double NTotal() const { return fNTotal; }   // all events at this flag in the input file

   // One particle of component ic: position (mm), momentum components (MeV/c).
   template <class Uniform>
   bool Generate(int ic, Uniform&& uniform, double& x, double& y, double& px, double& py, double& pz) const
   {
      const Component& C = fComp[ic];
      const int n = C.c.size();
      double v[kD];
      for (int attempt = 0; attempt < 10000; ++attempt) {
         int i = std::min(n - 1, (int)(uniform() * n));
         double g[kD + 1];
         for (int d = 0; d < kD; d += 2) {          // Box-Muller
            double u1 = uniform(), u2 = uniform();
            if (u1 <= 0) u1 = 1e-300;
            double r = std::sqrt(-2. * std::log(u1)), ph = 2. * M_PI * u2;
            g[d] = r * std::cos(ph);
            g[d + 1] = r * std::sin(ph);
         }
         bool ok = true;
         for (int a = 0, k = 0; a < kD; ++a) {
            double s = 0;
            for (int b = 0; b <= a; ++b, ++k) s += C.L[i][k] * g[b];
            v[a] = C.c[i][a] + s;
            if (v[a] < C.lo[a] || v[a] > C.hi[a]) ok = false;
         }
         if (!ok || v[2] * v[2] + v[3] * v[3] >= 1 || v[4] <= 0) continue;
         x = v[0]; y = v[1];
         px = v[2] * v[4];
         py = v[3] * v[4];
         pz = std::sqrt(v[4] * v[4] - px * px - py * py);
         return true;
      }
      return false;
   }

   // One particle from all components, chosen with their relative abundances (active
   // normalization; components with fraction 0 are never generated);
   // returns the component index, -1 if all components are switched off.
   template <class Uniform>
   int GenerateAny(Uniform&& uniform, double& x, double& y, double& px, double& py, double& pz) const
   {
      double tot = TotalFraction();
      if (tot <= 0) return -1;
      double u = uniform() * tot, s = 0;
      int ic = -1;
      for (int i = 0; i < (int)fComp.size(); ++i) {
         if (fComp[i].frac <= 0) continue;
         ic = i;
         s += fComp[i].frac;
         if (u < s) break;
      }
      Generate(ic, uniform, x, y, px, py, pz);
      return ic;
   }

private:
   double fEnergy = 0, fZ = 0, fNTotal = 0;
   int fFlag = 0;
   std::vector<Component> fComp;
   std::string fMode = "data";
};

#endif
