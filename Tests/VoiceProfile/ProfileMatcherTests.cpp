#include "VoiceProfile/ProfileMatcher.hpp"
#include "c-api.h"
#include <cstdio>
#include <map>
#include <string>
#include <cassert>

int main(int argc,char **argv) {
    std::map<std::string,personal::Profile> positives,negatives;
    for (int i=1;i<argc;i++) {
        auto w=SherpaOnnxReadWave(argv[i]);
        assert(w && w->sample_rate==16000);
        std::vector<float> samples(8000);
        samples.insert(samples.end(),w->samples,w->samples+w->num_samples);
        samples.resize(samples.size()+16000);
        SherpaOnnxFreeWave(w);
        auto path=std::string(argv[i]);
        auto name=path.substr(path.rfind('/')+1);
        auto voice=name.substr(0,name.find_first_of("-0123456789"));
        bool positive=name.find("-Hey Skydive.wav")!=std::string::npos;
        personal::Segmenter segmenter;
        for(size_t j=0;j<samples.size();j+=512)
            segmenter.feed(samples.data()+j,std::min<size_t>(512,samples.size()-j),
                [&](const personal::Pattern &pattern) {
                    if(positive) positives[voice].push_back(pattern);
                    else negatives[voice].push_back(pattern);
                });
    }
    int accepted=0,rejected=0,total=0;
    for(const auto &[voice,items]:positives) {
        assert(items.size()==3);
        const float limit=personal::cutoff(items);
        assert(limit>0);
        for(const auto &item:items)
            accepted+=personal::matches(item,items,limit);
        for(const auto &item:negatives[voice]) {
            ++total;
            if (!personal::matches(item,items,limit)) ++rejected;
            else printf("near match in %s\n",voice.c_str());
        }
    }
    printf("%zu profiles, %d enrollment examples matched, %d/%d other segments rejected\n",
        positives.size(),accepted,rejected,total);
    assert(personal::cutoff({})==0);
    assert(positives.size()==14 && accepted==42 && total>=145 && total-rejected<=4);
}
