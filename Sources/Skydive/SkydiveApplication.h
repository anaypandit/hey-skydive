#pragma once
#import <AppKit/AppKit.h>

static NSString *const skydiveBundleID = @"com.openai.sky.dive";

static inline BOOL isSkydiveApp(NSURL *url) {
    if (!url.isFileURL || ![url.pathExtension.lowercaseString isEqual:@"app"]) return NO;
    NSBundle *bundle=[NSBundle bundleWithURL:url];
    return [bundle.bundleIdentifier isEqual:skydiveBundleID] && bundle.executableURL &&
        [NSFileManager.defaultManager isExecutableFileAtPath:bundle.executableURL.path];
}

// Skydive is often installed outside Applications and hidden in the file picker.
// Prefer the exact running bundle. Never substitute ChatGPT or Hey Skydive.
static inline NSURL *skydiveAppURL() {
    for (NSRunningApplication *app in [NSRunningApplication runningApplicationsWithBundleIdentifier:skydiveBundleID])
        if (!app.terminated && isSkydiveApp(app.bundleURL)) return app.bundleURL;
    NSURL *local=[NSURL fileURLWithPath:[@"~/.codex/skydive/Skydive.app" stringByExpandingTildeInPath] isDirectory:YES];
    if (isSkydiveApp(local)) return local;
    NSURL *registered=[NSWorkspace.sharedWorkspace URLForApplicationWithBundleIdentifier:skydiveBundleID];
    if (isSkydiveApp(registered)) return registered;
    NSURL *chat=[NSWorkspace.sharedWorkspace URLForApplicationWithBundleIdentifier:@"com.openai.codex"];
    NSURL *embedded=[chat URLByAppendingPathComponent:@"Contents/Resources/Skydive.app" isDirectory:YES];
    return isSkydiveApp(embedded) ? embedded : nil;
}
