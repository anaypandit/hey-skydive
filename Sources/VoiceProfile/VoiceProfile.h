#pragma once
#import <Foundation/Foundation.h>
#include "VoiceProfile/NeuralMatcher.hpp"

namespace neural {
static inline NSURL *profileURL() {
    NSURL *base=[NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory
                                                    inDomains:NSUserDomainMask].firstObject;
    return [[base URLByAppendingPathComponent:@"Hey Skydive" isDirectory:YES]
            URLByAppendingPathComponent:@"WakeProfile.plist"];
}
static inline NSData *encodePattern(const Pattern &sample) {
    return [NSData dataWithBytes:sample.data() length:sample.size()*sizeof(Frame)];
}
static inline Pattern decodePattern(NSData *d) {
    if(![d isKindOfClass:NSData.class] || d.length%sizeof(Frame) ||
       d.length != width*sizeof(Frame)) return {};
    Pattern result(d.length/sizeof(Frame));
    [d getBytes:result.data() length:d.length];
    for(const auto &frame:result) for(float f:frame)
        if(!std::isfinite(f) || std::abs(f)>1.001f) return {};
    return result;
}
static inline NSDictionary *readProfile(NSURL *url) {
    NSDictionary *dict=[NSDictionary dictionaryWithContentsOfURL:url error:nil];
    if((![dict[@"version"] isEqual:@1] && ![dict[@"version"] isEqual:@2]) || ![dict[@"phrase"] isKindOfClass:NSString.class] ||
       ![dict[@"samples"] isKindOfClass:NSArray.class] || [dict[@"samples"] count]!=3) return nil;
    return dict;
}
static inline Profile decodeProfile(NSArray *array) {
    Profile result;
    if(array.count!=3) return {};
    for(NSData *data in array) {
        auto sample=decodePattern(data);
        if(sample.empty()) return {};
        result.push_back(std::move(sample));
    }
    return result;
}
static inline Profile loadProfile(NSString *phrase, NSString *inputUID=nil) {
    NSDictionary *dict=readProfile(profileURL());
    if (![dict[@"version"] isEqual:@2] || [dict[@"phrase"] caseInsensitiveCompare:phrase]!=NSOrderedSame) return {};
    // Keep the original pronunciation for the Mac when a headset is trained.
    if (inputUID.length && [dict[@"headsetUID"] isEqual:inputUID] &&
        [dict[@"headsetSamples"] isKindOfClass:NSArray.class]) {
        auto headset=decodeProfile(dict[@"headsetSamples"]);
        if (cutoff(headset)>0) return headset;
    }
    return decodeProfile(dict[@"samples"]);
}
static inline BOOL saveProfile(NSURL *url, NSString *phrase, const Profile &profile, NSString *headsetUID=nil) {
    if(!phrase.length || !cutoff(profile)) return NO;
    NSMutableArray *samples=[NSMutableArray array];
    for(auto &p:profile) [samples addObject:encodePattern(p)];
    NSDictionary *record=@{@"version":@2,@"phrase":phrase,@"samples":samples};
    if (headsetUID.length) {
        NSDictionary *prior=readProfile(url);
        if ([prior[@"version"] isEqual:@2] && [prior[@"phrase"] caseInsensitiveCompare:phrase]==NSOrderedSame &&
            cutoff(decodeProfile(prior[@"samples"]))>0) {
            record=@{@"version":@2,@"phrase":phrase,@"samples":prior[@"samples"],
                     @"headsetUID":headsetUID,@"headsetSamples":samples};
        }
    }
    NSData *data=[NSPropertyListSerialization dataWithPropertyList:record
                          format:NSPropertyListBinaryFormat_v1_0 options:0 error:nil];
    NSFileManager *fm=NSFileManager.defaultManager;
    NSURL *dir=url.URLByDeletingLastPathComponent;
    if(![fm createDirectoryAtURL:dir withIntermediateDirectories:YES
                       attributes:@{NSFilePosixPermissions:@0700} error:nil]) return NO;
    if(![data writeToURL:url options:NSDataWritingAtomic error:nil]) return NO;
    [fm setAttributes:@{NSFilePosixPermissions:@0600} ofItemAtPath:url.path error:nil];
    [url setResourceValue:@YES forKey:NSURLIsExcludedFromBackupKey error:nil];
    return YES;
}
static inline int sensitivity(NSString *name) {
    return [name isEqual:@"More sensitive"]?1:[name isEqual:@"Fewer false triggers"]?2:0;
}
}
