#include "VoiceProfile/NeuralMatcher.hpp"
#include "c-api.h"
#include <cassert>
#include <cstdio>
#include <string>

int main(int argc,char **argv) {
    assert(argc==4);
    using namespace neural;
    auto read=[](const char *file){
        auto wav=SherpaOnnxReadWave(file);
        assert(wav && wav->sample_rate==16000);
        std::vector<float> x(16000,0);
        x.insert(x.end(),wav->samples,wav->samples+wav->num_samples);
        x.resize(x.size()+16000);SherpaOnnxFreeWave(wav);
        return x;
    };
    Stream stream(argv[1]);
    Profile profile;
    auto speak=[&](const std::vector<float>&x,int chunk,bool enroll,auto scored){
        for(int k=0;k<x.size();k+=chunk)
            stream.feed(x.data()+k,std::min(chunk,(int)x.size()-k),enroll,
                [&](auto &w){profile.push_back(w);},scored);
    };
    auto phrase=read(argv[2]),other=read(argv[3]);
    for(int chunk:{256,512,1024})
        speak(phrase,chunk,true,[](auto&){return false;});
    assert(profile.size()==3);
    Matcher m(profile);
    assert(m.threshold(1)>0 && m.threshold(1)<m.threshold(0) && m.threshold(0)<m.threshold(2));
    assert(cutoff({})==0);
    int hits=0;
    auto assess=[&](auto &window) {
        if(m.score(window)<m.threshold(1))return false;
        ++hits;return true;
    };
    speak(phrase,137,false,assess);
    assert(hits==1);
    speak(other,482,false,assess);
    assert(hits==1);
    speak(phrase,1024,false,assess);
    assert(hits==2);
    puts("PASS neural enrollment, uneven buffers, one wake per phrase, rearming and unrelated speech");
}
