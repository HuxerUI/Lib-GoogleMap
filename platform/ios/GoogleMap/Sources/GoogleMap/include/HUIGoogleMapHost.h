#pragma once

#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

/// Hosts the native map for one HuxerUI platform view. Access it on the main thread.
@interface HUIGoogleMapHost : UIView

/// Forwards events to HuxerUI. Return YES for a marker tap to consume the native action.
/// Marker taps are synchronous. Other events are dispatched on the main queue.
@property(nonatomic, copy, nullable) BOOL (^emit)(NSString* name, id _Nullable value);

/// Updates the map in place unless the iOS map ID changes.
/// @param options Complete map configuration encoded by the C++ adapter.
- (void)applyOptions:(NSDictionary*)options;

/// Reports the current command availability to a newly connected controller on the main queue.
- (void)syncAvailability;

/// Submits a camera request to the active map.
/// @param command Camera operation requested by the controller.
/// @param arguments Encoded camera target, relative zoom change or nil for cancellation.
/// @return YES if the map accepted the request.
- (BOOL)performCommand:(NSString*)command arguments:(nullable id)arguments;

/// Discards pending events, detaches the delegate and releases the map and overlays.
- (void)dispose;

@end

NS_ASSUME_NONNULL_END
