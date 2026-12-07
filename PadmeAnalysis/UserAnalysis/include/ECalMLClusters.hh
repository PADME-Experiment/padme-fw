#ifndef ECalMLClusters_h
#define ECalMLClusters_h

#include "PadmeVAnalyser.hh"

class ECalMLClusters: public  PadmeVAnalyser {
public:
  ECalMLClusters(){;};
  ECalMLClusters(const char *s,int valid, int verb);
  ECalMLClusters(const char *s);
  ~ECalMLClusters(){;};

  virtual Bool_t InitHistos();
  virtual double ComputeInvariantMass(Double_t E1, Double_t E2, Double_t PosX1, Double_t PosX2, Double_t PosY1, Double_t PosY2);
  virtual double ComputeCalibratedCluEnergy(TRecoVCluster* clu);
  virtual double ComputeClusterRadius(TRecoVCluster* clu);
  virtual Bool_t Process();  
  virtual Bool_t Finalize(){return true;}


private:
  float coefficients[32][32];
  float constants[32][32];
  
};


#endif
