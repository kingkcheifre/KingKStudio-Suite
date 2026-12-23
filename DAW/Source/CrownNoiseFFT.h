
#pragma once
// Fixed-size overlap-add spectral noise reduction. All storage is prepared up front.
struct CrownNoiseFFT {
  static constexpr int N=512,H=128,cap=1024,bins=N/2+1;
  juce::dsp::FFT fft{9};
  float input[2][N]{},output[2][cap]{},window[N]{},work[2][2*N]{},gain[2][bins]{};
  std::array<std::atomic<float>,bins> profile{};
  float noise[bins]{};
  int pos=0,read=0,filled=0,hop=0;
  CrownNoiseFFT(){
    for(int i=0;i<N;++i)window[i]=std::sqrt(.5f-.5f*std::cos(6.28318530718f*(i+.5f)/N));
    reset();
  }
  void reset(){
    for(auto& c:input)std::fill_n(c,N,0.f);
    for(auto& c:output)std::fill_n(c,cap,0.f);
    for(auto& c:gain)std::fill_n(c,bins,1.f);
    pos=read=filled=hop=0;
  }
  void clearProfile(){for(int k=0;k<bins;++k){noise[k]=0;profile[k].store(0,std::memory_order_relaxed);}}
  void restoreProfile(){for(int k=0;k<bins;++k)noise[k]=profile[k].load(std::memory_order_relaxed);}
  void tick(const float* in,float* out,float* dry,int channels,double sr,float sensitivity,float reduction,
            float speed,float smoothing,int quality,int resolution,bool learn,bool link){
    for(int c=0;c<2;++c){
      dry[c]=input[c][pos];input[c][pos]=in[juce::jmin(c,channels-1)];
      out[c]=output[c][read];output[c][read]=0;
    }
    pos=(pos+1)%N;read=(read+1)%cap;filled=juce::jmin(N,filled+1);
    if(++hop<H||filled<N)return;
    hop=0;
    for(int c=0;c<2;++c){
      std::fill_n(work[c],2*N,0.f);
      for(int i=0;i<N;++i)work[c][i]=input[c][(pos+i)%N]*window[i];
      fft.performRealOnlyForwardTransform(work[c]);
    }
    float learnRate=1-std::exp(-float(H)/(juce::jmax(.1f,speed)*float(sr)));
    float floorGain=juce::Decibels::decibelsToGain(-reduction);
    for(int k=0;k<bins;++k){
      float mag[2];
      for(int c=0;c<2;++c)mag[c]=std::hypot(work[c][2*k],work[c][2*k+1]);
      float observed=link?.5f*(mag[0]+mag[1]):juce::jmin(mag[0],mag[1]);
      if(learn||noise[k]==0||observed<noise[k]*1.4f)
        noise[k]+=learnRate*(observed-noise[k]);
      profile[k].store(noise[k],std::memory_order_relaxed);
      for(int c=0;c<2;++c){
        float m=link?observed:mag[c];
        float ratio=noise[k]*(.5f+sensitivity*.025f)/(m+1.e-8f);
        float target=juce::jmax(floorGain,1.f-juce::jlimit(0.f,1.f,ratio));
        float rate=1.f/(1.f+smoothing*.04f*(1+quality+resolution));
        gain[c][k]+=rate*(target-gain[c][k]);
      }
    }
    for(int c=0;c<2;++c){
      for(int k=0;k<bins;++k){
        work[c][2*k]*=gain[c][k];work[c][2*k+1]*=gain[c][k];
      }
      fft.performRealOnlyInverseTransform(work[c]);
      for(int i=0;i<N;++i)output[c][(read+i)%cap]+=work[c][i]*window[i]*.5f;
    }
  }
};
