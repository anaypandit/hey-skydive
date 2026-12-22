#pragma once
#include <Accelerate/Accelerate.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include <limits>

// 20 ms frames of speech shape, normalized for level and microphone response.
// Only feature sequences for explicitly enrolled phrases leave this object.
namespace personal {
constexpr int hop = 320, dimensions = 15, bands = 32;
using Frame = std::array<float,dimensions>;
using Pattern = std::vector<Frame>;
using Profile = std::vector<Pattern>;

class Segmenter {
    using Block = std::array<float,hop>;
    FFTSetup fft = vDSP_create_fftsetup(9,kFFTRadix2);
    Block input{}, window{};
    std::vector<Block> audio;
    std::vector<float> powers;
    int pos=0, tail=0, warm=0;
    bool active=false, overflow=false;
    float floor=1e-7f;
    std::array<float,257> mel{};
    std::array<std::array<float,bands>,dimensions-1> basis{};

    Frame extract(const Block &x, float peak) {
        float re[512]={},im[512]={};
        for (int k=1;k<hop;k++) re[k]=(x[k]-.96f*x[k-1])*window[k];
        DSPSplitComplex split{re,im};
        vDSP_fft_zip(fft,&split,1,9,kFFTDirection_Forward);
        float spec[bands+2]={};
        for (int k=3;k<=242;++k) {
            int bin=int(mel[k]);
            // Use a relative noise floor shaped by the pre-emphasis filter.
            // This stops mic hiss and codec silence dominating log energies.
            float baseline=peak*.003f*.003f*127*(1.9216-1.92*cos(2*M_PI*k/512));
            float frac=mel[k]-bin, p=re[k]*re[k]+im[k]*im[k]+baseline;
            spec[bin]+=p*(1-frac);
            spec[bin+1]+=p*frac;
        }
        Frame f{};
        for (int b=0;b<bands;++b) {
            float logPower=std::log(spec[b+1]+1e-10f);
            for (int d=0;d<dimensions-1;++d) f[d]+=basis[d][b]*logPower;
        }
        return f;
    }
    Pattern pattern() {
        if (!fft || overflow || powers.empty()) return {};
        float peak=*std::max_element(powers.begin(),powers.end());
        float limit=std::max(peak*.001f, floor*5);
        int start=0,end=(int)powers.size();
        while(start<end && powers[start]<limit) ++start;
        while(end>start && powers[end-1]<limit) --end;
        if(end-start<14 || end-start>125) return {};
        Pattern result;
        float meanEnergy=0;
        for(int i=start;i<end;i++) {
            Frame f=extract(audio[i],peak);
            f.back()=std::log(std::max(powers[i]/peak,1e-4f));
            meanEnergy+=f.back()/(end-start);
            result.push_back(f);
        }
        for(auto &f:result) {
            f.back()=.5f*(f.back()-meanEnergy);
            float mag=1;
            for(int j=0;j<dimensions;j++) {
                mag+=f[j]*f[j];
            }
            for(auto &v:f) v/=std::sqrt(mag);
        }
        return result;
    }
    template<class Callback> void frame(Callback &completed) {
        float p=0;
        for (auto v:input) p+=v*v/hop;
        if (!active) {
            if (warm<10) {
                floor=std::max(1e-9f,std::min(1e-5f,(floor*warm+p)/(warm+1)));
                ++warm;
            } else {
                floor+= (p<floor?.12f:.025f)*(std::min(p,floor*3)-floor);
                floor=std::max(1e-9f,floor);
            }
            if(p>std::max(5e-7f, floor*9)) active=true;
            else if (audio.size()>=4) {
                audio.erase(audio.begin()); powers.erase(powers.begin());
            }
        }
        if(audio.size()<145) {audio.push_back(input);powers.push_back(p);}
        else overflow=true;
        if(!active) return;
        tail=p>std::max(2.5e-7f, floor*4)?0:tail+1;
        if(tail>=10) {
            Pattern phrase=pattern();
            active=false; overflow=false; tail=0;
            audio.clear(); powers.clear();
            if(!phrase.empty()) completed(phrase);
        } else if (overflow) {
            // Recover even if ambient noise rises abruptly.
            floor+=.08f*(std::min(p,10*floor)-floor);
        }
    }
public:
    Segmenter() {
        for(int i=0;i<hop;i++) window[i]=.54f-.46f*cos(2*M_PI*i/(hop-1));
        for(int i=0;i<257;i++) mel[i]=(bands+1)*log1p(i*31.25/700.)/log1p(8000./700.);
        for(int d=0;d<dimensions-1;++d) for(int b=0;b<bands;++b)
            basis[d][b]=std::sqrt(2.f/bands)*cos(M_PI*(d+1)*(b+.5)/bands);
        audio.reserve(145); powers.reserve(145);
    }
    Segmenter(const Segmenter &)=delete;
    ~Segmenter(){ if(fft) vDSP_destroy_fftsetup(fft); }
    template<class Callback> void feed(const float *samples,int n,Callback completed) {
        while(n>0) {
            int take=std::min(n,hop-pos);
            std::copy_n(samples,take,input.data()+pos);
            pos+=take; samples+=take; n-=take;
            if(pos==hop) {pos=0;frame(completed);}
        }
    }
};

// DTW with a bounded alignment window and a cost for insertion/deletion. Time is
// normalized to allow the same phrase to be spoken at different speeds.
inline float distance(const Pattern &a,const Pattern &b) {
    int m=int(a.size()),n=int(b.size());
    if(!n || !m || n>125 || m>125 || std::max(n,m)>1.85f*std::min(n,m)) return 2;
    std::array<float,126> prev,cur;
    prev.fill(1e6f); prev[0]=0;
    for(int i=1;i<=m;++i) {
        cur.fill(1e6f);
        for(int j=1;j<=n;++j) {
            if(std::abs(float(i)/m-float(j)/n)>.26f) continue;
            float d=0;
            for(int k=0;k<dimensions;++k) {
                float v=a[i-1][k]-b[j-1][k]; d+=v*v;
            }
            cur[j]=d+std::min(prev[j-1],std::min(prev[j],cur[j-1])+.1f);
        }
        prev=cur;
    }
    return prev[n]/std::max(m,n);
}
inline float score(const Pattern &candidate,const Profile &profile) {
    float best=2,second=2;
    for(auto &saved:profile) {
        float d=distance(candidate,saved);
        if(d<best) {second=best;best=d;}
        else second=std::min(second,d);
    }
    return .65f*best+.35f*second;
}

// Calibrate each profile separately. Measure how well each sample is
// predicted by the other two. Never accept arbitrary dissimilar examples.
inline float cutoff(const Profile &p, int sensitivity=0) {
    if (p.size()!=3) return 0;
    float worst=0;
    for(int i=0;i<3;i++) {
        float a=distance(p[i],p[(i+1)%3]), b=distance(p[i],p[(i+2)%3]);
        if(std::min(a,b)>1.3f || std::max(a,b)>1.6f) return 0;
        worst=std::max(worst,.65f*std::min(a,b)+.35f*std::max(a,b));
    }
    float cap=sensitivity==1?.80f:sensitivity==2?.65f:.76f;
    float scale=sensitivity==1?1.08f:sensitivity==2?.91f:1.02f;
    return std::clamp(worst*scale,.04f,cap);
}
inline bool matches(const Pattern &p,const Profile &profile,float limit) {
    if(limit<=0 || profile.size()!=3) return false;
    float s=score(p,profile);
    if(s>=limit) return false;
    // Spectral similarity alone isn't enough. Require a better match in
    // the correct order than backwards, even with a consistent speaker.
    return s < .84f*score(Pattern(p.rbegin(),p.rend()),profile);
}
}
