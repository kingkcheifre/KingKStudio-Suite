#pragma once
// Stereo-linked granular shifter. Same phase and delay on both strings of a stereo pair.
struct CrownTone {
    juce::AudioBuffer<float> line;
    int head=0;double phase=0;
    float aa[2][4]{},mix=0,ratio=1,body[2]{},reso[2]{},env[2]{},low[2]{},gate[2]{1,1};
    int hold[2]{};
    void prepare(double sr){
        for(auto& v:smoothed)v=1.f;
        analyser={};analyser.prepare(sr);matchRate=sr;
        matchSlew=float(-std::expm1(-1./(.008*sr)));
        for(auto& v:measured)v=0;for(auto& row:filter)row[0]=row[1]=0;
        line.setSize(2,int(sr*.08)+64);line.clear();head=0;phase=0;mix=0;ratio=1;
        for(int c=0;c<2;++c){std::fill_n(aa[c],4,0.f);body[c]=reso[c]=env[c]=low[c]=0;gate[c]=1;hold[c]=0;}
    }
    static int centre(double sr,bool studio){return juce::roundToInt(sr*(studio?.024:.009));}
    void shift(juce::AudioBuffer<float>& b,double sr,int semis,bool studio){
        if(!semis&&mix==0)return;
        int size=line.getNumSamples();double span=2.*centre(sr,studio)-8.;
        float target=std::exp2(semis/12.f);
        float alpha=1-std::exp(-6.283185f*.44f/juce::jmax(1.f,target));
        if(!mix)ratio=target;
        for(int i=0;i<b.getNumSamples();++i){
            mix=juce::jlimit(0.f,1.f,mix+float((semis?1:-1)*250./sr));
            if(semis)ratio+=float((target-ratio)*700./sr);
            float w=.5f-.5f*std::cos(float(phase*6.283185307));
            for(int c=0;c<b.getNumChannels();++c){
                float x=b.getSample(c,i),filtered=x;
                for(auto& stage:aa[c]){stage+=alpha*(filtered-stage);filtered=stage;}
                auto p=line.getWritePointer(c);p[head]=ratio>1?filtered:x;
                auto read=[&](double pos){
                    double at=head-4-pos*span;if(at<0)at+=size;
                    int a=int(at);float t=float(at-a);
                    float v=p[a],prev=p[(a+size-1)%size],next=p[(a+1)%size],last=p[(a+2)%size];
                    return v+.5f*t*(next-prev+t*(2*prev-5*v+4*next-last+t*(3*(v-next)+last-prev)));
                };
                float y=w*read(phase)+(1-w)*read(phase<.5?phase+.5:phase-.5);
                b.setSample(c,i,x+mix*(y-x));
            }
            phase+=(1.-ratio)/span;phase-=std::floor(phase);head=(head+1)%size;
        }
    }
    void finish(juce::AudioBuffer<float>& b,double sr,float warmth,float depth,float freq,float threshold,float response){
        if(!warmth&&!depth)return;
        double theta=6.283185*juce::jmin(double(freq),sr*.41)/sr;
        float k=float(std::tan(theta*.5)),norm=1/(1+k*(k+.6f));
        float a=float(-std::expm1(-1000./(response*sr))),bass=float(-std::expm1(-6.283185*140/sr));
        for(int c=0;c<b.getNumChannels();c++)for(int i=0;i<b.getNumSamples();i++){
            float x=b.getSample(c,i);
            body[c]+=bass*(x-body[c]);
            auto& s=filter[c];
            float band=(s[0]+k*(x-s[1]))*norm,lp=s[1]+k*band;
            s[0]=2*band-s[0];s[1]=2*lp-s[1];
            float level=.6f*std::abs(band);
            env[c]+=(level-env[c])*(level>env[c]?a:.16f*a);
            float reduction=depth*juce::jmax(0.f,1-threshold/(env[c]+.000001f));
            b.setSample(c,i,x+body[c]*warmth-.6f*band*reduction);
        }
    }
    float filter[2][2]{};
    struct Spectrum {
        float state[2][4]{},power[5]{},a[4]{};
        void prepare(double sr){
            for(int i=0;i<4;i++)a[i]=float(-std::expm1(-6.283185*(160*(1<<(i*2)))/sr));
        }
        float process(float x,int c,const float* gains){
            float sum=0,prior=0;
            for(int j=0;j<5;j++){
                float v=x;
                if(j<4){auto& s=state[c][j];s+=a[j]*(x-s);v=s;}
                float y=v-prior;power[j]+=y*y;prior=v;sum+=y*(gains?gains[j]:1.f);
            }
            return sum;
        }
        void reset(){std::fill_n(power,5,0.f);}
    } analyser;
    std::atomic<float> measured[5]{};
    float smoothed[5]{1,1,1,1,1};
    double matchRate=0;
    float matchSlew=0;
    void match(juce::AudioBuffer<float>& b,double sr,float amount,const float* curve,float lower,float upper,float limit,float soften){
        float gains[5];
        float bands[]={80,320,1280,5120,14000};
        bool active=false;
        if(matchRate!=sr){
            analyser.prepare(sr);matchRate=sr;
            matchSlew=float(-std::expm1(-1./(.008*sr)));
        }
        const float slew=matchSlew;
        for(int i=0;i<5;++i){
          float mean=(curve[juce::jmax(0,i-1)]+2*curve[i]+curve[juce::jmin(4,i+1)])*.25f;
          float delta=curve[i]+soften*(mean-curve[i]);
          gains[i]=(bands[i]<lower||bands[i]>upper)?1.f:juce::Decibels::decibelsToGain(juce::jlimit(-limit,limit,delta)*amount);
          active|=gains[i]!=1.f||smoothed[i]!=1.f;
        }
        analyser.reset();
        for(int i=0;i<b.getNumSamples();i++){
            if(active)for(int j=0;j<5;++j){
              float diff=gains[j]-smoothed[j];
              smoothed[j]=std::abs(diff)<.0001f?gains[j]:smoothed[j]+slew*diff;
            }
            for(int c=0;c<b.getNumChannels();c++){
              float y=analyser.process(b.getSample(c,i),c,smoothed);if(active)b.setSample(c,i,y);
            }
        }
        float blend=float(-std::expm1(-b.getNumSamples()/sr));
        for(int j=0;j<5;j++)measured[j]=measured[j].load()+blend*(analyser.power[j]/(b.getNumSamples()*b.getNumChannels())-measured[j]);
    }
    bool reference(juce::File f,float* gains)const{
        juce::WavAudioFormat fmt;
        std::unique_ptr<juce::AudioFormatReader> r(fmt.createReaderFor(f.createInputStream().release(),true));
        if(!r||r->sampleRate<8000||r->sampleRate>384000||r->lengthInSamples<128)return false;
        int length=int(juce::jmin(double(r->lengthInSamples),r->sampleRate*12));
        Spectrum s;s.prepare(r->sampleRate);
        juce::AudioBuffer<float> data(2,2048);
        for(int j=0;j<length;j+=2048){
            int n=juce::jmin(2048,length-j);if(!r->read(&data,0,n,j,true,true))return false;
            for(int c=0;c<juce::jmin(2,int(r->numChannels));c++)for(int i=0;i<n;i++)s.process(data.getSample(c,i),c,nullptr);
        }
        float total=0,mine=0;for(int k=0;k<5;k++){total+=s.power[k];mine+=measured[k];}
        if(!(total>.0001f&&mine>1.e-8f))return false;
        for(int k=0;k<5;k++)gains[k]=juce::jlimit(-9.f,9.f,10*std::log10((s.power[k]/total+.0001f)/(measured[k]/mine+.0001f)));
        return true;
    }
    static bool align(juce::File left,juce::File right,float& ms,bool& invert){
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> a(wav.createReaderFor(left.createInputStream().release(),true)),b(wav.createReaderFor(right.createInputStream().release(),true));
        if(!a||!b||a->sampleRate!=b->sampleRate||a->sampleRate<8000||a->sampleRate>384000)return false;
        int max=int(a->sampleRate*.005),size=4*max;
        juce::AudioBuffer<float> x(1,size),y(1,size);
        if(!a->read(&x,0,size,0,true,false)||!b->read(&y,0,size,0,true,false))return false;
        float best=0;int delta=0;
        for(int d=-max;d<=max;d++){
            float dot=0;for(int i=juce::jmax(0,d);i<juce::jmin(size,size+d);i++)dot+=x.getSample(0,i)*y.getSample(0,i-d);
            if(std::abs(dot)>std::abs(best)){best=dot;delta=d;}
        }
        if(std::abs(best)<1.e-9f)return false;
        ms=float(delta*1000/a->sampleRate);invert=best<0;return true;
    }
};
