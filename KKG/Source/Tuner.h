#pragma once
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>
struct KkgTuner {
 static constexpr int N=4096;
 std::array<std::atomic<float>,N> ring{};
 std::atomic<unsigned> written{0}; std::atomic<float> hz{8000};
 unsigned pos=0; int count=0; float sum=0;
 void push(const float* in,int n,double rate) noexcept {
  int stride=std::max(1,int(rate/8000)); hz.store(float(rate/stride),std::memory_order_relaxed);
  for(int i=0;i<n;++i){sum+=in[i];if(++count>=stride){ring[pos%N].store(sum/count,std::memory_order_relaxed);++pos;count=0;sum=0;}}
  written.store(pos,std::memory_order_release);
 }
 float detect() const noexcept {
  auto end=written.load(std::memory_order_acquire);if(end<N)return 0;
  std::array<float,N> x{};float mean=0,energy=0;
  for(int i=0;i<N;++i){x[i]=ring[(end-N+i)%N].load(std::memory_order_relaxed);mean+=x[i];}mean/=N;
  for(auto& v:x){v-=mean;energy+=v*v;}if(energy/N<1e-7f)return 0;
  float sr=hz.load(std::memory_order_relaxed);int hi=std::min(N/3,int(sr/25)),lo=std::max(2,int(sr/1400));
  std::array<float,N/3+2> d{};float total=0;
  for(int lag=1;lag<=hi;++lag){float v=0;for(int j=0;j<N-hi;++j){float z=x[j]-x[j+lag];v+=z*z;}total+=v;d[lag]=total>0?v*lag/total:1;}
  for(int lag=lo;lag<hi;++lag)if(d[lag]<.15f){while(lag<hi && d[lag+1]<d[lag])++lag;float shift=0;if(lag>1&&lag<hi){float den=d[lag-1]-2*d[lag]+d[lag+1];if(std::abs(den)>1e-8f)shift=.5f*(d[lag-1]-d[lag+1])/den;}return sr/(lag+shift);}
  return 0;
 }
 struct Reading{int midi;float cents;};
 static Reading note(float f){if(!(f>0))return {-1,0};float m=69+12*std::log2(f/440);int n=int(std::round(m));return {n,100*(m-n)};}
};
