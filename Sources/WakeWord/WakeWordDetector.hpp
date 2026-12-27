#pragma once
#include "c-api.h"
#include "Audio/NoiseFilter.hpp"
#include <memory>
#include "WakeWord/PhraseTokenizer.hpp"
#include <string>
#include <stdexcept>

#include <cstring>
#include <array>
#include <vector>
#include <algorithm>

struct WakeWord {
    const char *name;
    const char *tokens;
    int trailingBlanks = 1;
    const char *sensitiveAlternatives = nullptr;
};

// BPE segmentations from the bundled English GigaSpeech model.
inline constexpr WakeWord words[] = {
    // Give the decoder time to hear the ending and reject near matches.
    {"Computer", "▁COMP U TER\n▁COMP U TE @ignore\n▁COM M U TER @ignore\n"
                 "▁COMP U TER S @ignore\n▁COMP U T ING @ignore\n", 3},
    // Give similar sounds competing paths so they needn't resolve to "Sky".
    {"Hey Sky", "▁HE Y ▁S K Y\n▁HE Y ▁S K Y E\n"
                "▁HE Y ▁S CO T T @ignore\n▁HE Y ▁S K Y PE @ignore\n▁HE Y ▁GU Y S @ignore\n"},
    {"Jarvis", "▁JA R VI S\n▁JA R ▁VI S\n▁JA R VI CE\n"},
    {"Skydive", "▁S K Y D IVE\n▁S K Y ▁DI VE\n"},
    {"Hey Skydive", "▁HE Y ▁S K Y D IVE\n▁HE Y ▁S K Y ▁DI VE\n", 1,
        "▁HE Y ▁S K Y ▁DR IVE @ignore\n▁HE Y ▁S K Y D RI VE @ignore\n"
        "▁HE Y ▁S K Y ▁DI E @weak\n▁HE Y ▁S K Y ▁TIME @ignore\n"},
    {"Sky", "▁S K Y\n▁S K Y E\n▁S K Y PE @ignore\n▁S CO T T @ignore\n"},
    {"Hey Computer", "▁HE Y ▁COMP U TER\n▁HE Y ▁COMP U TE @ignore\n"
                     "▁HE Y ▁COM M U TER @ignore\n▁HE Y ▁COMP U TER S @ignore\n",3},
    {"Hey Jarvis", "▁HE Y ▁JA R VI S\n▁HE Y ▁JA R ▁VI S\n▁HE Y ▁JA R VI CE\n"}
};

// Own both strings at the call site until Detector has copied the tokens.
// Apply the prefix separately so the 48-character limit is for the word alone.
inline WakeWord keywordForPhrase(const std::string &dir, const std::string &phrase, std::string &tokens) {
    for (const auto &word : words) if (word.name==phrase) return word;
    const bool hey=phrase.rfind("Hey ",0)==0;
    // A pre-toggle custom phrase like "Hey Jo" could have a short base.
    tokens=(hey ? "▁HE Y " : "") + customTokens(dir,hey ? phrase.substr(4) : phrase,1);
    return {phrase.c_str(),tokens.c_str(),2};
}

struct Tuning {
    const char *name;
    float score, threshold;
    bool widerSearch = false;
};
inline constexpr Tuning levels[] = {
    {"Balanced", 1.2f, .12f},
    {"More sensitive", 1.45f, .07f, true},
    {"Fewer false triggers", .8f, .29f}
};

// One detector per audio callback queue.
class Detector {
    const SherpaOnnxKeywordSpotter *model = nullptr;
    const SherpaOnnxOnlineStream *stream = nullptr;
    const SherpaOnnxOnlineStream *filtered = nullptr;
    const SherpaOnnxOnlineStream *slower = nullptr;
    std::unique_ptr<NoiseFilter> filter;
    const SherpaOnnxOnlineStream *aligned = nullptr;
    int remaining = 0, cooldown = 0;
    bool alignSpeech = false;
    // Keep half a second of context plus the current 10 ms block.
    static constexpr int hop = 160, preRoll = 8160;
    std::array<float, preRoll> recent{};
    int cursor = 0, quiet = 0;
    float background = 1e-7f;
public:
    explicit Detector(std::string dir, WakeWord word = words[0], Tuning tuning = levels[0]) {
        auto enc = dir + "/encoder.onnx", dec = dir + "/decoder.onnx";
        auto join = dir + "/joiner.onnx", tokens = dir + "/tokens.txt";
        SherpaOnnxKeywordSpotterConfig c{};
        c.feat_config.sample_rate = 16000;
        c.feat_config.feature_dim = 80;
        c.model_config.transducer.encoder = enc.c_str();
        c.model_config.transducer.decoder = dec.c_str();
        c.model_config.transducer.joiner = join.c_str();
        c.model_config.tokens = tokens.c_str();
        c.model_config.num_threads = 1;
        c.model_config.provider = "cpu";
        // Keep more candidate paths for the longer phrase. Include competing
        // "sky drive" paths to avoid accepting those as a wake.
        bool wide = tuning.widerSearch && word.sensitiveAlternatives;
        std::string phrases(word.tokens);
        alignSpeech = wide;
        if (wide) {
            phrases += word.sensitiveAlternatives;
            filter = std::make_unique<NoiseFilter>();
        }
        c.keywords_buf = phrases.c_str();
        c.keywords_buf_size = (int)phrases.size();
        c.max_active_paths = wide ? 8 : 4;
        c.num_trailing_blanks = word.trailingBlanks;
        c.keywords_score = tuning.score;
        c.keywords_threshold = tuning.threshold;
        model = SherpaOnnxCreateKeywordSpotter(&c);
        if (!model) throw std::runtime_error("Could not load the wake word model");
        stream = SherpaOnnxCreateKeywordStream(model);
        if (!stream) {
            SherpaOnnxDestroyKeywordSpotter(model);
            throw std::runtime_error("Could not initialize the audio stream");
        }
        if (wide) {
            filtered = SherpaOnnxCreateKeywordStream(model);
            slower = SherpaOnnxCreateKeywordStream(model);
        }
    }
    Detector(const Detector &) = delete;
    Detector &operator=(const Detector &) = delete;
    ~Detector() {
        if (filtered) SherpaOnnxDestroyOnlineStream(filtered);
        if (slower) SherpaOnnxDestroyOnlineStream(slower);
        if (aligned) SherpaOnnxDestroyOnlineStream(aligned);
        SherpaOnnxDestroyOnlineStream(stream);
        SherpaOnnxDestroyKeywordSpotter(model);
    }
    void reset() {
        if (aligned) SherpaOnnxDestroyOnlineStream(aligned);
        aligned = nullptr;
        remaining = cooldown = 0;
        if (filter) {
            filter = std::make_unique<NoiseFilter>();
            if (filtered) SherpaOnnxDestroyOnlineStream(filtered);
            if (slower) SherpaOnnxDestroyOnlineStream(slower);
            filtered = SherpaOnnxCreateKeywordStream(model);
            slower = SherpaOnnxCreateKeywordStream(model);
        }
        recent.fill(0);
        cursor = quiet = 0;
        background = 1e-7f;
        auto fresh = SherpaOnnxCreateKeywordStream(model);
        if (!fresh) throw std::runtime_error("Could not create fresh stream");
        SherpaOnnxDestroyOnlineStream(stream);
        stream = fresh;
    }
    bool feed(const float *samples, int count, int rate = 16000) {
        if (!alignSpeech || rate != 16000) return decode(stream, samples, count, rate);
        bool hit = false;
        while (count > 0) {
            int n = std::min(count, hop - cursor % hop);
            std::copy_n(samples, n, recent.data() + cursor);
            samples += n;
            count -= n;
            cursor += n;
            if (cursor % hop) continue;
            auto block = recent.data() + cursor - hop;
            float power = 0;
            for (int i=0; i<hop; ++i) power += block[i]*block[i];
            power /= hop;
            // Measure 10 ms blocks independently of the device's buffer size.
            // Track the noise floor slowly during speech, quickly in silence.
            background += (power < background ? .15f : .02f) *
                          (std::min(power, background*2) - background);
            background = std::max(background, 1e-9f);
            bool speech = power > std::max(1e-8f, background*6);
            // The paths share one acoustic model and one duplicate guard.
            bool match = decode(stream, block, hop, rate);
            float cleaned[hop];
            filter->process(block, cleaned);
            if (filtered) match |= decode(filtered, cleaned, hop, rate);
            if (slower) {
                // A modest tempo shift gives the decoder a different alignment
                // when speech is rushed or the room blurs syllable endings.
                constexpr int length = 184;
                float shifted[length];
                for (int i=0; i<length; ++i) {
                    float position = float(i)*hop/length;
                    int left = static_cast<int>(position);
                    shifted[i] = cleaned[left] + (position-left)*(cleaned[std::min(left+1,hop-1)]-cleaned[left]);
                }
                match |= decode(slower, shifted, length, rate);
            }
            // Also align at a new speech onset after 300 ms of relative quiet.
            if (speech && quiet >= 30 && !aligned && !cooldown) {
                aligned = SherpaOnnxCreateKeywordStream(model);
                if (aligned) {
                    remaining = 240;
                    if (cursor < preRoll) decode(aligned, recent.data()+cursor, preRoll-cursor, rate);
                    if (cursor > hop) decode(aligned, recent.data(), cursor-hop, rate);
                }
            }
            if (aligned) {
                match |= decode(aligned, block, hop, rate);
                if (match || --remaining == 0 || (!speech && quiet >= 74)) {
                    SherpaOnnxDestroyOnlineStream(aligned);
                    aligned = nullptr;
                }
            }
            if (cooldown) --cooldown;
            else if (match) {
                hit = true;
                cooldown = 90;
            }
            quiet = speech ? 0 : std::min(75,quiet+1);
            cursor %= preRoll;
        }
        return hit;
    }
private:
    bool decode(const SherpaOnnxOnlineStream *stream, const float *samples, int count, int rate) {
        SherpaOnnxOnlineStreamAcceptWaveform(stream, rate, samples, count);
        bool hit = false;
        while (SherpaOnnxIsKeywordStreamReady(model, stream)) {
            SherpaOnnxDecodeKeywordStream(model, stream);
            auto result = SherpaOnnxGetKeywordResult(model, stream);
            if (!result) continue;
            if (result->keyword && *result->keyword) {
                if (std::strcmp(result->keyword, "weak") == 0) {
                    // A weak final consonant needs a distinct "dive" syllable.
                    // Don't bridge unrelated noise or a long pause into "Skydive".
                    const auto *t = result->timestamps;
                    if (t && result->count == 7 && t[2]-t[1] < .5f &&
                        t[6]-t[4] > .19f) hit = true;
                } else if (std::strcmp(result->keyword, "ignore") != 0) hit = true;
                SherpaOnnxResetKeywordStream(model, stream);
            }
            SherpaOnnxDestroyKeywordResult(result);
        }
        return hit;
    }
};

// A personal template can match the ending alone. Require a recent independent
// "Hey" detection before accepting a learned match, then consume it once.
class HeyGate {
    // Only run the extra model on candidates. Keep a bounded, in-memory ring
    // and forget it after each match or enrollment attempt.
    Detector prefix;
    std::vector<float> ring,clip;
    int pos=0;
public:
    explicit HeyGate(const std::string &dir, bool longPhrase=false)
        : prefix(dir,{"Hey","▁HE Y\n",1},{"Prefix",2.1f,.03f}),
          ring(longPhrase ? 43200 : 25600), clip(ring.size()+4800) {}
    void feed(const float *data,int count) {
        while (count>0) {
            int n=std::min(count,(int)ring.size()-pos);
            std::copy_n(data,n,ring.begin()+pos);
            pos=(pos+n)%ring.size();
            data+=n;count-=n;
        }
    }
    bool take(bool enrolling=false, bool retryFaster=false) {
        std::rotate_copy(ring.begin(),ring.begin()+pos,ring.end(),clip.begin());
        // A small shift gives fast speech another alignment against the decoder.
        bool found=false;
        for (int skip:{0,480}) {
            prefix.reset();
            if (prefix.feed(clip.data()+skip,(int)clip.size()-skip)) {found=true;break;}
        }
        // A slower or muffled "Hey" can fail at the normal rate. Only retry
        // after a full personal match, and still require the prefix itself.
        if(!found && !enrolling && retryFaster) {
            // Exclude the last half second so the ending can't supply the
            // prefix. Require agreement at two different decoder offsets.
            std::fill(clip.begin()+ring.size()-8000, clip.end(), 0);
            constexpr float speed=1.10f;
            const int n=int((clip.size()-1)/speed);
            for(int i=0;i<n;++i) {
                float position=i*speed;
                int j=int(position);
                clip[i]=clip[j]+(position-j)*(clip[j+1]-clip[j]);
            }
            int votes=0;
            for(int skip:{0,320,960,1280}) {
                prefix.reset();
                if(prefix.feed(clip.data()+skip,n-skip) && ++votes==2) {found=true;break;}
            }
        }
        std::fill(clip.begin(),clip.end(),0);
        if (found || enrolling) std::fill(ring.begin(),ring.end(),0);
        return found;
    }
};
