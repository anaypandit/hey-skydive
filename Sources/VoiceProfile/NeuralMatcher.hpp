#pragma once
#include "VoiceProfile/WakeEmbedding.hpp"
#include "VoiceProfile/ProfileMatcher.hpp"

namespace neural {
// Match changes in speech over time as well as absolute similarities.
// The latter alone can be high for silence, or for a steady noise floor.
constexpr int width=11;
inline float dot(const Frame &a,const Frame &b) {
    float sum=0;
    for(int k=0;k<96;k++) sum+=a[k]*b[k];
    return sum;
}
// Center and whiten against a reference distribution of synthetic
// speech. Common features of unrelated words carry much less weight.
inline Frame whiten(Frame x) {
    #include "VoiceProfile/SpeechStats.inc"
    Frame z{};
    for(int i=0;i<96;i++) x[i]-=mean[i];
    for(int i=0;i<96;i++) z[i]=dot(transform[i],x);
    float d=std::sqrt(std::max(dot(z,z),1e-7f));
    for(auto &v:z)v/=d;
    return z;
}
inline Pattern whiten(Pattern x) {
    for(auto &f:x)f=whiten(f);
    return x;
}
inline float similarity(const Pattern &x,const Pattern &y) {
    if(x.size()!=width || y.size()!=width)return 0;
    float best=0;
    for(int o=-2;o<=2;o++) {
        float d=0;
        int n=width-std::abs(o);
        for(int t=0;t<n;t++)d+=dot(x[t+std::max(o,0)],y[t+std::max(-o,0)]);
        best=std::max(best,d/n-.013f*std::abs(o));
    }
    return best;
}
class Matcher {
    Profile refs;
public:
    explicit Matcher(const Profile &p) {
        for(auto &x:p)refs.push_back(whiten(x));
    }
    float score(const Pattern &candidate, bool checkEnding=false) const {
        if(refs.size()!=3 || candidate.size()!=width)return 0;
        auto x=whiten(candidate);
        float best=0,second=0;
        for(const auto &r:refs) {
            // The start of “Hey Skydive” alone can match most of a template.
            // Require agreement on the last four frames (320 ms) as well.
            // A rolling window gets a fresh chance every 80 ms.
            if(checkEnding) {
                float ending=0;
                for(int t=width-4;t<width;t++) ending+=dot(x[t],r[t]);
                if(ending/4 < .25f) continue;
            }
            float v=similarity(x,r);
            if(v>best){second=best;best=v;}else second=std::max(second,v);
        }
        return .8f*best+.2f*second;
    }
    float threshold(int sensitivity) const {
        if(refs.size()!=3)return 0;
        float worst=2;
        for(int i=0;i<3;i++) {
            float a=similarity(refs[i],refs[(i+1)%3]),b=similarity(refs[i],refs[(i+2)%3]);
            worst=std::min(worst,std::max(a,b));
        }
        if(worst<.31f)return 0;
        return std::clamp(worst-.04f,.504f,.595f)+(sensitivity==1?-.037f:sensitivity==2?.055f:0);
    }
};
inline float cutoff(const Profile &p,int sensitivity=0) {
    return Matcher(p).threshold(sensitivity);
}
inline bool matches(const Pattern &sample,const Profile &profile,float threshold) {
    return threshold>0 && Matcher(profile).score(sample)>=threshold;
}

// Voice activity is only used for locating enrollment examples. Once set up,
// the 80 ms sliding detector never waits for silence to delimit a phrase.
class Stream {
    Encoder encoder;
    Pattern window;
    std::unique_ptr<personal::Segmenter> segment;
    int cooldown=0;
    bool learning=false;
public:
    explicit Stream(const std::string &dir):encoder(dir){window.reserve(width);}
    template<class Example,class Scored> void feed(const float* data,int n,bool enroll,Example example,Scored scored) {
        if(enroll!=learning) {
            learning=enroll;
            window.clear();
            encoder.reset();
            cooldown=0;
            segment.reset(enroll?new personal::Segmenter:nullptr);
        }
        while(n>0) {
            int take=learning?std::min(n,personal::hop):n;
            encoder.feed(data,take,[&](Frame f){
                float length=std::sqrt(std::max(1.e-9f,dot(f,f)));
                for(auto &v:f)v/=length;
                if(window.size()==width)window.erase(window.begin());
                window.push_back(f);
                if(learning || window.size()<width) return;
                if(cooldown>0){--cooldown;return;}
                if(scored(window)) cooldown=10;
            });
            if(learning) segment->feed(data,take,[&](const personal::Pattern&){
                if(window.size()==width)example(window);
            });
            data+=take;n-=take;
        }
    }
};
}
