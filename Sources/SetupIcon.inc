// Drag a reference to the running bundle, even for a user-local installation.
@interface SetupIcon : NSImageView <NSDraggingSource>
@end
@implementation SetupIcon
- (BOOL)acceptsFirstMouse:(NSEvent *)event { return YES; }
- (void)mouseDown:(NSEvent *)event {}
- (void)mouseDragged:(NSEvent *)event {
    NSDraggingItem *item=[[NSDraggingItem alloc] initWithPasteboardWriter:NSBundle.mainBundle.bundleURL];
    [item setDraggingFrame:self.bounds contents:self.image];
    [self beginDraggingSessionWithItems:@[item] event:event source:self];
}
- (NSDragOperation)draggingSession:(NSDraggingSession *)session sourceOperationMaskForDraggingContext:(NSDraggingContext)context {
    return NSDragOperationCopy | NSDragOperationLink | NSDragOperationGeneric;
}
@end
