#pragma once
#import <ApplicationServices/ApplicationServices.h>
#import <Foundation/Foundation.h>

static NSString *const skydiveBundleID = @"com.openai.sky.dive";

// A grant for a different app is insufficient on systems with per-app control.
static inline BOOL skydiveAccess(BOOL prompt=NO) {
    NSMutableDictionary *options=[NSMutableDictionary dictionary];
    if (prompt) options[(__bridge NSString *)kAXTrustedCheckOptionPrompt]=@YES;
#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 270300
    if (@available(macOS 27.3,*))
        options[(__bridge NSString *)kAXTrustedCheckOptionTargetBundleIdentifier]=skydiveBundleID;
#endif
    return AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)options);
}
