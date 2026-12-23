#include "VoiceProfile/NeuralMatcher.hpp"
#include "WakeWord/WakeWordDetector.hpp"
#include <cassert>
#include <cstdio>
#include <vector>

// Pass the directory containing the model files and the synthetic clip folder.
int main(int argc,char **argv) {
    assert(argc==3);
    std::string dir=argv[1],folder=argv[2];
    auto clip=[&](const std::string &name) {
        auto wav=SherpaOnnxReadWave((folder+"/"+name+".wav").c_str());
        assert(wav && wav->sample_rate==16000);
        std::vector<float> x(16000,0);
        x.insert(x.end(),wav->samples,wav->samples+wav->num_samples);
        x.resize(x.size()+16000); SherpaOnnxFreeWave(wav);
        return x;
    };
    int ok=0, total=0, wrong=0, rejected=0, learned=0, missed=0;
    for (std::string word:{"Skydive","Computer","Sky","Jarvis","Nova","Blue Moon"}) {
        std::string phrase="Hey "+word, t1,t2;
        auto base=keywordForPhrase(dir,word,t1),full=keywordForPhrase(dir,phrase,t2);
        assert(std::string(full.tokens).rfind("▁HE Y ",0)==0);
        assert(std::string(base.tokens).rfind("▁HE Y ",0)!=0);
        Detector on(dir,full,levels[1]),off(dir,base,levels[1]);
        auto detect=[](Detector &d,const std::vector<float>&x) {
            int hits=0;
            d.reset();
            for(int j=0;j<x.size();j+=320)
                hits+=d.feed(x.data()+j,std::min(320,(int)x.size()-j));
            return hits;
        };
        for(std::string voice:{"Samantha","Daniel","Karen"}) {
            auto bare=clip(voice+"-"+word),both=clip(voice+"-"+phrase);
            int onFull=detect(on,both),offBare=detect(off,bare),onBare=detect(on,bare);
            total+=2;ok+=(onFull==1)+(offBare==1);wrong+=onBare;
            neural::Stream stream(dir);
            neural::Profile profile;
            HeyGate gate(dir);
            bool requireHey=true;
            auto play=[&](const std::vector<float>&samples,int chunk,bool enroll) {
                neural::Matcher matcher(profile);
                float threshold=matcher.threshold(1);
                int hits=0;
                for(int j=0;j<samples.size();j+=chunk) {
                    int n=std::min(chunk,(int)samples.size()-j);
                    if(requireHey)gate.feed(samples.data()+j,n);
                    stream.feed(samples.data()+j,n,enroll,[&](auto &example) {
                        if(!requireHey || gate.take(true)) profile.push_back(example);
                    },[&](auto &window) {
                        if(!threshold || matcher.score(window)<threshold || (requireHey && !gate.take())) return false;
                        ++hits; return true;
                    });
                }
                return hits;
            };
            for(int size:{256,512,1024})play(both,size,true);
            int yes=play(both,137,false),no=play(bare,482,false);
            rejected+=no;
            if(profile.size()==3 && yes==1)learned++;else missed++;
            if(onFull!=1 || onBare || offBare!=1 || no || yes!=1 || profile.size()!=3)
                printf("%s %s generic full %d bare %d unexpected %d, enrollment %zu learned %d unexpected %d\n",
                    voice.c_str(),word.c_str(),onFull,offBare,onBare,profile.size(),yes,no);
            requireHey=false;
            profile.clear();
            for(int size:{256,512,1024})play(bare,size,true);
            int bareLearned=play(bare,137,false);
            if(profile.size()==3 && bareLearned==1)learned++;
            else { ++missed;printf("%s %s bare enrollment %zu learned %d\n",voice.c_str(),word.c_str(),profile.size(),bareLearned); }
        }
    }
    printf("Generic %d/%d, bare words with Hey required %d/18. Trained %d/%d, bare words with Hey required %d/18.\n",
        ok,total,wrong,learned,learned+missed,rejected);
    return (ok<total-2 || wrong || missed>1 || rejected)?1:0;
}
