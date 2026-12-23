#pragma once
#import <Foundation/Foundation.h>
#include "WakeWord/PhraseTokenizer.hpp"

// The menu stores a word. Only the full spoken phrase selects a voice profile.
namespace wake {
inline NSArray<NSString *> *presets() {
    return @[@"Skydive", @"Computer", @"Sky", @"Jarvis"];
}
inline BOOL hasHey(NSString *text) {
    return [text.lowercaseString hasPrefix:@"hey "];
}
inline NSString *base(NSString *text) {
    if (!text.length) return @"";
    NSArray *parts=[text componentsSeparatedByCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    NSString *word=[[parts filteredArrayUsingPredicate:[NSPredicate predicateWithFormat:@"length > 0"]] componentsJoinedByString:@" "];
    while (hasHey(word)) word=[word substringFromIndex:4];
    for (NSString *preset in presets())
        if (word.length && [word caseInsensitiveCompare:preset]==NSOrderedSame) return preset;
    return word;
}
inline NSString *spoken(NSString *word, BOOL requireHey) {
    return requireHey ? [@"Hey " stringByAppendingString:word] : word;
}
inline NSString *phrase(NSUserDefaults *settings) {
    return spoken([settings stringForKey:@"WakeWord"] ?: @"Skydive", [settings boolForKey:@"RequireHey"]);
}
inline void saveCustom(NSUserDefaults *settings, NSString *input, const std::string &dir) {
    NSString *word=base(input);
    if ([word.lowercaseString isEqual:@"hey"])
        throw std::runtime_error("Enter a word after “Hey”, such as Nova.");
    customTokens(dir,word.UTF8String);
    if (![presets() containsObject:word]) [settings setObject:word forKey:@"CustomWake"];
    [settings setObject:word forKey:@"WakeWord"];
}
inline void removeCustom(NSUserDefaults *settings) {
    if ([[settings stringForKey:@"WakeWord"] isEqual:[settings stringForKey:@"CustomWake"]])
        [settings setObject:@"Computer" forKey:@"WakeWord"];
    [settings removeObjectForKey:@"CustomWake"];
}
inline void migrate(NSUserDefaults *settings) {
    if ([settings objectForKey:@"RequireHey"]) return;
    NSString *previous=[settings stringForKey:@"WakeWord"] ?: @"Hey Skydive";
    NSString *word=base(previous);
    NSString *custom=base([settings stringForKey:@"CustomWake"]);
    if (custom.length && ![presets() containsObject:custom])
        [settings setObject:custom forKey:@"CustomWake"];
    else [settings removeObjectForKey:@"CustomWake"];
    [settings setObject:word.length ? word : @"Skydive" forKey:@"WakeWord"];
    [settings setBool:hasHey(previous) forKey:@"RequireHey"];
}
}
