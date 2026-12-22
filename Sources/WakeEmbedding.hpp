#pragma once
#include "onnxruntime_c_api.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <stdexcept>
#include <vector>

// Streaming implementation of the openWakeWord audio front end.
// Keep a short rolling window in memory. No transcription, file I/O or network.
namespace neural {
using Frame=std::array<float,96>;
using Pattern=std::vector<Frame>;
using Profile=std::vector<Pattern>;
struct Ort {
    const OrtApi *api=OrtGetApiBase()->GetApi(ORT_API_VERSION);
    OrtEnv *env=nullptr;
    OrtSessionOptions *options=nullptr;
    OrtMemoryInfo *memory=nullptr;
    OrtSession *mel=nullptr,*embedding=nullptr;
    void check(OrtStatus *s) {
        if(!s) return;
        std::string message=api->GetErrorMessage(s);
        api->ReleaseStatus(s);
        throw std::runtime_error(message);
    }
    void load(const std::string &dir) {
        if(!api) throw std::runtime_error("Wake runtime unavailable");
        check(api->CreateEnv(ORT_LOGGING_LEVEL_ERROR,"wake",&env));
        check(api->CreateSessionOptions(&options));
        check(api->SetIntraOpNumThreads(options,1));
        check(api->SetInterOpNumThreads(options,1));
        check(api->CreateCpuMemoryInfo(OrtArenaAllocator,OrtMemTypeDefault,&memory));
        check(api->CreateSession(env,(dir+"/melspectrogram.onnx").c_str(),options,&mel));
        check(api->CreateSession(env,(dir+"/embedding_model.onnx").c_str(),options,&embedding));
    }
    ~Ort(){
        if(embedding)api->ReleaseSession(embedding);
        if(mel)api->ReleaseSession(mel);
        if(memory)api->ReleaseMemoryInfo(memory);
        if(options)api->ReleaseSessionOptions(options);
        if(env)api->ReleaseEnv(env);
    }
    void run(OrtSession *session,float *src,size_t n,std::initializer_list<int64_t> shape,
             float *dest,size_t count) {
        struct Values {
            const OrtApi *a;
            OrtValue *input=nullptr,*output=nullptr;
            OrtTensorTypeAndShapeInfo *info=nullptr;
            ~Values(){
                if(input)a->ReleaseValue(input);
                if(output)a->ReleaseValue(output);
                if(info)a->ReleaseTensorTypeAndShapeInfo(info);
            }
        } v{api};
        check(api->CreateTensorWithDataAsOrtValue(memory,src,n*sizeof(float),shape.begin(),shape.size(),
                              ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT,&v.input));
        const char *in=session==mel?"input":"input_1", *out=session==mel?"output":"conv2d_19";
        check(api->Run(session,nullptr,&in,&v.input,1,&out,1,&v.output));
        check(api->GetTensorTypeAndShape(v.output,&v.info));
        size_t len=0;
        check(api->GetTensorShapeElementCount(v.info,&len));
        if(len!=count) throw std::runtime_error("Wrong output length "+std::to_string(len));
        void *raw=nullptr;
        check(api->GetTensorMutableData(v.output,&raw));
        std::copy_n(static_cast<float*>(raw),count,dest);
    }
};
class Encoder {
    static constexpr int hop=1280,overlap=480,frames=76,bins=32;
    Ort ort;
    std::array<float,overlap+hop> chunk{};
    std::array<float,bins*frames> spectrum{};
    int cursor=0;
    Frame encode() {
        std::move(spectrum.begin()+8*bins,spectrum.end(),spectrum.begin());
        auto dest=spectrum.data()+(frames-8)*bins;
        ort.run(ort.mel,chunk.data(),chunk.size(),{1,overlap+hop},dest,8*bins);
        for(int k=0;k<8*bins;k++) dest[k]=dest[k]/10.f+2.f;
        std::copy_n(chunk.begin()+hop,overlap,chunk.begin());
        Frame f;
        ort.run(ort.embedding,spectrum.data(),spectrum.size(),{1,frames,bins,1},f.data(),f.size());
        return f;
    }
public:
    explicit Encoder(const std::string &dir) {
        ort.load(dir);
        reset();
    }
    void reset(){cursor=0;chunk.fill(0);spectrum.fill(1);}
    template<class Callback> void feed(const float *s,int count,Callback completed) {
        while(count>0) {
            int n=std::min(hop-cursor,count);
            for(int k=0;k<n;k++) chunk[overlap+cursor+k]=std::clamp(s[k],-1.f,1.f)*32767.f;
            count-=n;cursor+=n;s+=n;
            if(cursor==hop) {cursor=0;completed(encode());}
        }
    }
};
}
