#pragma once
// Symmetric, windowed FIR derived from the actual cascaded biquad magnitude.
struct CrownLinearEQ {
  static constexpr int N=512, taps=257, latency=128;
  juce::dsp::FFT fft{9};
  std::array<float,2*N> bins{};
  std::array<float,taps> kernel{};
  float history[2][taps]{};
  int head=0;
  std::array<float,32> previous{};
  bool valid=false;
  void reset(){for(auto& h:history)std::fill_n(h,taps,0.f);head=0;valid=false;}
  template<class Filter> void update(const Filter* filters,const float* enabled,double sr,int stages,int resolution){
    std::array<float,32> signature{};
    signature[30]=float(stages);signature[31]=float(resolution);
    for(int b=0;b<5;++b){
      signature[b*6]=float(filters[b].b0);signature[b*6+1]=float(filters[b].b1);
      signature[b*6+2]=float(filters[b].b2);signature[b*6+3]=float(filters[b].a1);
      signature[b*6+4]=float(filters[b].a2);signature[b*6+5]=enabled[b];
    }
    if(valid&&signature==previous)return;
    previous=signature;valid=true;bins.fill(0);
    for(int k=0;k<=N/2;++k){
      auto z=std::polar(1.,-6.28318530718*k/N);
      std::complex<double> response(1,0);
      for(int b=0;b<5;++b)if(enabled[b]>.5f){
        auto& f=filters[b];
        response*=std::pow((f.b0+f.b1*z+f.b2*z*z)/(1.+f.a1*z+f.a2*z*z),stages);
      }
      bins[2*k]=float(std::abs(response));
    }
    fft.performRealOnlyInverseTransform(bins.data());
    for(int i=0;i<taps;++i){
      int delta=i-latency;
      float window=std::pow(.5f+.5f*std::cos(3.14159265359f*delta/(latency+1)),float(3-resolution));
      kernel[i]=bins[(delta+N)%N]*window;
    }
  }
  float tick(int ch,float x){
    history[ch][head]=x;float y=0;int at=head;
    for(int i=0;i<taps;++i){y+=kernel[i]*history[ch][at];if(--at<0)at=taps-1;}
    return y;
  }
  void advance(){if(++head==taps)head=0;}
};
