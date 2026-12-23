#include "WakeWord/WakeWordDetector.hpp"
#include <algorithm>
#include <cstdio>
#include <random>
#include <vector>

// Every clip must trigger at most once. Keep the same listener for the
// entire sequence, varying the phase of each utterance against the decoder.
int main(int argc, char **argv) {
    if (argc < 4) return 2;
    for (auto word : words) for (auto tune : levels) {
        Detector one(argv[1],word,tune);
        std::vector<float> silence(16000);
        if (one.feed(silence.data(),silence.size())) return 3;
    }
    puts("All 8 preset phrases x 3 sensitivity levels initialized and rejected silence");
    int failures=0;
    for (bool room : {false,true}) for (int chunk : {160,512,1024}) {
        Detector detector(argv[1],words[4],levels[1]);
        std::mt19937 rng(72 + chunk);
        std::normal_distribution<float> noise(0,.00045);
        int hits=0, positives=0, falseHits=0, negatives=0;
        for (int i=2; i<argc; i++) {
            auto wav=SherpaOnnxReadWave(argv[i]);
            if (!wav || wav->sample_rate!=16000) return 4;
            std::vector<float> frames((i==2 ? 80000 : 0) + rng()%13000);
            frames.insert(frames.end(),wav->samples,wav->samples+wav->num_samples);
            frames.resize(frames.size()+22000);
            SherpaOnnxFreeWave(wav);
            if (room) for (int j=(int)frames.size()-1; j>=0; --j) {
                float echo=j>1600 ? .35f*frames[j-500]+.18f*frames[j-1600] : 0;
                frames[j]=.08f*(frames[j]+echo)+noise(rng);
            }
            int count=0;
            for (size_t j=0;j<frames.size();j+=chunk)
                count+=detector.feed(frames.data()+j,std::min<size_t>(chunk,frames.size()-j));
            bool expected=std::strstr(argv[i],"-Hey Skydive.wav");
            if (expected) { positives++; hits+=(count>0); }
            else negatives++;
            falseHits+=std::max(0,count-int(expected));
            if (count!=int(expected)) printf("%d %s  ",count,argv[i]);
        }
        printf("\n%s, %d sample buffers: %d/%d detected, %d false or duplicate, %d negatives\n",
               room?"room":"clean",chunk,hits,positives,falseHits,negatives);
        fflush(stdout);
        failures+=!positives || falseHits || hits < positives-(room?3:0);
    }
    return failures ? 5 : 0;
}
