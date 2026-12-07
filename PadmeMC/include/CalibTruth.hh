#ifndef CalibTruth_h
#define CalibTruth_h 1
#include <vector>
#include "globals.hh"

struct CalibGammaTruth { G4int ptype; G4double E, X, Y, T; };

class CalibTruth {
public:
  static CalibTruth* GetInstance() { static CalibTruth inst; return &inst; }
  void Clear() { fGammas.clear(); }
  void Add(const CalibGammaTruth& g) { fGammas.push_back(g); }
  const std::vector<CalibGammaTruth>& Get() const { return fGammas; }
private:
  CalibTruth() {}
  std::vector<CalibGammaTruth> fGammas;
};
#endif
