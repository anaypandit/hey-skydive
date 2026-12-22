#pragma once
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <stdexcept>

// Unigram Viterbi segmentation using the scores from this model's SentencePiece vocabulary.
inline std::string customTokens(const std::string &dir, std::string phrase, int minimumLetters=3) {
    if (phrase.empty() || phrase.size()>48) throw std::runtime_error("Use up to 48 characters.");
    int letters=0;
    for (char &ch:phrase) {
        if (ch>='a' && ch<='z') ch-=32;
        if (ch>='A' && ch<='Z') ++letters;
        else if (ch!=' ') throw std::runtime_error("Use English letters and spaces only.");
    }
    if (letters<minimumLetters) throw std::runtime_error("Use at least three letters.");
    std::ifstream in(dir+"/unigram.txt");
    std::vector<std::pair<std::string,double>> vocab;
    std::string token; double score;
    while (in>>token>>score) vocab.emplace_back(token,score);
    if (vocab.empty()) throw std::runtime_error("Missing wake word vocabulary.");
    std::istringstream parts(phrase);
    std::string word, result;
    while (parts>>word) {
        word="▁"+word;
        std::vector<double> best(word.size()+1,-1e9);
        std::vector<std::string> paths(word.size()+1);
        best[0]=0;
        for (size_t i=0;i<word.size();++i) if (best[i]>-1e9)
            for (auto &[piece,value]:vocab) {
                size_t j=i+piece.size();
                if (j<=word.size() && word.compare(i,piece.size(),piece)==0 && best[i]+value>best[j]) {
                    best[j]=best[i]+value;
                    paths[j]=paths[i]+piece+" ";
                }
            }
        if (paths.back().empty()) throw std::runtime_error("Try a different spelling.");
        result+=paths.back();
    }
    result.back()='\n';
    return result;
}
