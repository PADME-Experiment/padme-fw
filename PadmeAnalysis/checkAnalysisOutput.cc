
void checkAnalysisOutput(){

  TFile *f = TFile::Open("/padmesf/PADME/20260508_KubratUPCalibrated_ana.root");
  TDirectory* dir = (TDirectory*) f->Get("ECalMLCalibration");
  TFile *outRoot = new TFile("/padmesf/PADME/20260508_KubratUPForCalib_analyzed.root","RECREATE");

  TH2F *timesChannels = new TH2F("timesChannels","Time difference angular coefficient for each channel",1024,0,1024,100,0,30);
  TH1F *timesChannels1D = new TH1F("timesChannels1D","Time Differnece",1024,0.0,1024);
  TH1F *ampsChannelsCoeff = new TH1F("ampsChannelsCoeff","Amplitude difference angular coefficient for each channel",1024,0,1024);
  TH1F *ampsChannelsCnst = new TH1F("ampsChannelsCnst","Amplitude difference constant for each channel",1024,0,1024);
  TH1F *coefficients = new TH1F("Angular coefficients","Angular Coefficients",1000,0.0,1.0);
  TF1 *f1 = new TF1("f1","gaus",-3,20);
  TF1 *f2 = new TF1("f2","pol1",3,80);
  //TF1 *fsat = new TF1("fsat","pol1",80,120);
  //f2->FixParameter(0,0);

  TF1 *fsat = new TF1("fsat","[0]*x/(1+[1]*x)",5,150);
  //TF1 *fsat = new TF1("fsat", "[0]*(1 - exp(-x/[1]))", 1, 250);

  Float_t consts[32][32];
  Float_t coeffs[32][32];

  Float_t sumcoef=0;
  Float_t sumconsts=0;
  Int_t count=0;

  Float_t meancoef;
  Float_t meanconst;

  for(int i = 0;i<32;i++){
    for(int j=0;j<32;j++) {
      consts[i][j]=0;
      coeffs[i][j]=0; 
    }
  }

  FILE *coeffFile;
  FILE *constsFile;

  coeffFile = fopen("2026_KubratUP_CalibCoefficients_Hits.dat","w");
  constsFile = fopen("2026_KubratUP_CalibConstants_Hits.dat","w");

  TH2D *AmpHistoAll = (TH2D*) dir->Get("ECalMLCalibration_ECalML_calib_all");
  TProfile *profAll = AmpHistoAll->ProfileX();
  profAll->Fit("f2","RROB");
  float cnstAll = f2->GetParameter("p0");
  float coeffAll = f2->GetParameter("p1");
  // profAll->Fit("fsat","RROB");
  // float cnstAllsat = fsat->GetParameter("p0");
  // float coeffAllsat = fsat->GetParameter("p1");

  //fsat->SetParameters(10, 0.001); // initial guesses (IMPORTANT)

  //profAll->Fit("fsat","RROB");

  //float p0_all = fsat->GetParameter(0);
  //float p1_all = fsat->GetParameter(1);
  

  for(int i=0;i<32;i++){
    for(int j=0;j<32;j++) {
      TH1F *TimeHisto = (TH1F*) dir->Get(Form("ECalMLCalibration_ECal_ECalML_singleHits_timediff_%d",(100*i+j)));
      TH2D *AmpHisto = (TH2D*) dir->Get(Form("ECalMLCalibration_ECalML_calib_%d",(100*i+j)));

      
      
      int numentries = AmpHisto->GetEntries();

      if(numentries>5){
        
      	TProfile *prof = AmpHisto->ProfileX();
	//prof->Fit("f2");
      
	TimeHisto->Fit("f1","R");
	// AmpHisto->Fit("f2","Q");

	// float cnst = f2->GetParameter("p0");
	// float coeff = f2->GetParameter("p1");
	// consts[i][j] = (-cnst/coeff);
	// coeffs[i][j] = (1/coeff);
	// //std::cout<<"Constant: "<<consts[i][j]<<" Coefficient: "<<coeffs[i][j]<<std::endl;
	  
	// fprintf(coeffFile,"%f ",coeffs[i][j]);
        // fprintf(constsFile,"%f ",consts[i][j]);

	// sumcoef+=coeffs[i][j];
	// sumconsts+=consts[i][j];
	// count+=1;

	// coefficients->Fill(coeffs[i][j]);
	
	float mean = f1->GetParameter(1);
	float sigma = f1->GetParameter(2);
	
	//timesChannels->Fill((i*j),mean);

	
	if(sigma < 5.) {
	  
	  prof->Fit("f2","RROB");
	  // AmpHisto->Fit("f2","Q");

	  float cnst = f2->GetParameter("p0");
	  float coeff = f2->GetParameter("p1");
	  consts[i][j] = (-cnst/coeff);
	  coeffs[i][j] = (1/coeff);
	//std::cout<<"Constant: "<<consts[i][j]<<" Coefficient: "<<coeffs[i][j]<<std::endl;

	  //fsat->SetParameters(p0_all, p1_all); // good initialization from global fit

	  //prof->Fit("fsat","RROB");

	  //float p0 = fsat->GetParameter(0);
	  //float p1 = fsat->GetParameter(1);

// redefine what you store (linear interpretation no longer valid!)
//consts[i][j] = p0;     // saturation scale
//coeffs[i][j] = p1;     // nonlinearity strength
	  
	fprintf(coeffFile,"%f ",coeffs[i][j]);
        fprintf(constsFile,"%f ",consts[i][j]);


	
	// if(i<10&&j<10){
	//   fprintf(coeffFile,"0%d 0%d %f\n",i,j,coeffs[i][j]);
	//   fprintf(constsFile,"0%d 0%d %f\n",i,j,consts[i][j]);
	// }
	// if(i<10&&j>=10){
	//   fprintf(coeffFile,"0%d %d %f\n",i,j,coeffs[i][j]);
	//   fprintf(constsFile,"0%d %d %f\n",i,j,consts[i][j]);
	// }
	// if(i>=10&&j<10){
	//   fprintf(coeffFile,"%d0 %d %f\n",i,j,coeffs[i][j]);
	//   fprintf(constsFile,"%d0 %d %f\n",i,j,consts[i][j]);
	// }
        // if(i>=10&&j>=10){
	//   fprintf(coeffFile,"%d %d %f\n",i,j,coeffs[i][j]);
	//   fprintf(constsFile,"%d %d %f\n",i,j,consts[i][j]);
	// }
	
	sumcoef+=coeffs[i][j];
	sumconsts+=consts[i][j];
	count+=1;

	coefficients->Fill(coeffs[i][j]);

	  timesChannels1D->SetBinContent(32*i+j+1,mean);
	  timesChannels1D->SetBinError(32*i+j+1,sigma);
	  ampsChannelsCoeff->SetBinContent(32*i+j+1,coeff);
	  ampsChannelsCnst->SetBinContent(32*i+j+1,cnst);
	}

	
      }
      else{
	fprintf(coeffFile,"%f ",coeffs[i][j]);
	fprintf(constsFile,"%f ",consts[i][j]);
      }
    }
    fprintf(coeffFile,"\n");
    fprintf(constsFile,"\n");
  }


      
    //   else{
  // 	if(i<10&&j<10){
  // 	  fprintf(coeffFile,"0%d 0%d %f\n",i,j,coeffs[i][j]);
  // 	  fprintf(constsFile,"0%d 0%d %f\n",i,j,consts[i][j]);
  // 	}
  // 	if(i<10&&j>=10){
  // 	  fprintf(coeffFile,"0%d %d %f\n",i,j,coeffs[i][j]);
  // 	  fprintf(constsFile,"0%d %d %f\n",i,j,consts[i][j]);
  // 	}
  // 	if(i>=10&&j<10){
  // 	  fprintf(coeffFile,"%d0 %d %f\n",i,j,coeffs[i][j]);
  // 	  fprintf(constsFile,"%d0 %d %f\n",i,j,consts[i][j]);
  // 	}
  // 	if(i>=10&&j>=10){
  // 	  fprintf(coeffFile,"%d %d %f\n",i,j,coeffs[i][j]);
  // 	  fprintf(constsFile,"%d %d %f\n",i,j,consts[i][j]);
  // 	}
  //     }
  //   }
  //   //fprintf(coeffFile,"\n");
  //   //fprintf(constsFile,"\n");
  // }

  meancoef=sumcoef/count;
  meanconst=sumconsts/count;

  //std::cout<<"Mean coefficient: "<<meancoef<<" Mean constant: "<<meanconst<<std::endl;
  //std::cout<<"All Constant: "<<-cnstAll/coeffAll<<" All Coefficient: "<<1/coeffAll<<std::endl;
  //std::cout<<"All Constant Sat: "<<-cnstAllsat/coeffAllsat<<" All Coefficient Sat: "<<1/coeffAllsat<<std::endl;
  
  TCanvas *c1 = new TCanvas();
  c1->cd();
  timesChannels1D->Draw();

  TCanvas *c2 = new TCanvas();
  c2->cd();
  ampsChannelsCoeff->Draw();

  TCanvas *c3 = new TCanvas();
  c3->cd();
  ampsChannelsCnst->Draw();

  TCanvas *c4 = new TCanvas();
  c4->cd();
  coefficients->Draw();
  
  fclose(coeffFile);
  fclose(constsFile);
  
  outRoot->Write();
}
