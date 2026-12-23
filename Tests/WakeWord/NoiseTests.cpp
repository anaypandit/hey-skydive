#include "WakeWord/WakeWordDetector.hpp"
#include <random>
#include <cmath>
#include <vector>
#include <cstdio>
#include <chrono>
// Keep a single stream for a sequence of utterances with varied gaps.
// Modes 0-3 cover clean speech, room reflections, fan noise and short gaps.
int main(int argc, char **argv){
 if(argc<3)return 2;
 auto start=std::chrono::steady_clock::now();
 int mode=atoi(argv[1]);
 std::mt19937 rng(1223+mode);
 std::normal_distribution<float> noise(0,1);
 Detector d("Hey Skydive.app/Contents/Resources",words[4],levels[1]);
 int h=0,n=0,fp=0,neg=0; double length=0;
 for(int i=2;i<argc;++i){
    auto w=SherpaOnnxReadWave(argv[i]);if(!w||w->sample_rate!=16000)return 2;
    int pre=(i==2 ? 35000 : 0)+rng()%5600;
    std::vector<float> f(pre);
    f.insert(f.end(),w->samples,w->samples+w->num_samples);
    f.resize(f.size()+(mode==3 ? 10400 : 18400));
    SherpaOnnxFreeWave(w);
    if(mode==1||mode==3)for(int j=int(f.size())-1;j>=0;--j){
       float echo=j>1600?.35f*f[j-500]+.18f*f[j-1600]:0;
       f[j]=.08f*(f[j]+echo)+noise(rng)*.00045f;
    }
    if(mode==2){
       float rumble=0;
       for(int j=0;j<f.size();j++){
          rumble=.96f*rumble+noise(rng)*.00013f;
          f[j]=.046f*f[j]+rumble+.00024f*noise(rng)+.0009f*sin(2*3.14159*120*j/16000);
       }
    }
    int k=0;for(int j=0;j<f.size();j+=512)k+=d.feed(f.data()+j,std::min(512,(int)f.size()-j));
    bool pos=strstr(argv[i],"-Hey Skydive.wav");
    if(pos){n++; h+=k>0;}else neg++;
    fp+=std::max(0,k-int(pos));
    if(k!=int(pos)) printf("%d %s\n",k,argv[i]);length+=f.size()/16000.;
 }
 double sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();
 printf("Mode %d: %d/%d detected, %d false or duplicate, %d negative, %.1f%% of audio duration.\n",mode,h,n,fp,neg,100*sec/length);
 return fp || (n && h<n*.70) ? 1 : 0;
}
