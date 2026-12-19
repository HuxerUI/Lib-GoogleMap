#import "HUIGoogleMapHost.h"

#import <GoogleMaps/GoogleMaps.h>

static CLLocationCoordinate2D Coordinate(NSDictionary* point) {
  return CLLocationCoordinate2DMake([point[@"latitude"] doubleValue], [point[@"longitude"] doubleValue]);
}

static NSDictionary* Location(CLLocationCoordinate2D point) {
  return @{@"latitude" : @(point.latitude), @"longitude" : @(point.longitude)};
}

static UIColor* StrokeColor(uint32_t argb) {
  return [UIColor colorWithRed:((argb >> 16) & 255) / 255.0
                         green:((argb >> 8) & 255) / 255.0
                          blue:(argb & 255) / 255.0
                         alpha:((argb >> 24) & 255) / 255.0];
}

static GMSMapViewType MapType(NSString* type) {
  if ([type isEqualToString:@"satellite"]) {
    return kGMSTypeSatellite;
  }
  if ([type isEqualToString:@"hybrid"]) {
    return kGMSTypeHybrid;
  }
  if ([type isEqualToString:@"terrain"]) {
    return kGMSTypeTerrain;
  }
  if ([type isEqualToString:@"none"]) {
    return kGMSTypeNone;
  }
  return kGMSTypeNormal;
}

// Preserve the directed interval even when the selected longitude span exceeds half the globe.
static GMSCoordinateBounds* Bounds(NSDictionary* value) {
  double west = [value[@"west"] doubleValue];
  double east = [value[@"east"] doubleValue];
  double south = [value[@"south"] doubleValue];
  double north = [value[@"north"] doubleValue];
  double span = east < west ? east + 360 - west : east - west;
  double middle = west + span / 2;
  if (middle > 180) {
    middle -= 360;
  }
  // Each half spans less than 180 degrees, so neither can wrap the other way.
  CLLocationCoordinate2D center = CLLocationCoordinate2DMake(south, middle);
  GMSCoordinateBounds* first = [[GMSCoordinateBounds alloc] initWithCoordinate:CLLocationCoordinate2DMake(north, west)
                                                                   coordinate:center];
  GMSCoordinateBounds* second = [[GMSCoordinateBounds alloc] initWithCoordinate:center
                                                                    coordinate:CLLocationCoordinate2DMake(north, east)];
  return [first includingBounds:second];
}

static BOOL ConfigureServices(void) {
  // The preview supplies a key via Info.plist. Other hosts can initialize GMSServices at app launch.
  NSString* key = [NSBundle.mainBundle objectForInfoDictionaryKey:@"HuxerUIGoogleMapsAPIKey"];
  if (key == nil) {
    @try {
      return [GMSServices sharedServices] != nil;
    } @catch (NSException* exception) {
      return NO;
    }
  }
  if (![key isKindOfClass:NSString.class] || key.length == 0 || [key hasPrefix:@"YOUR_"] || [key hasPrefix:@"$("]) {
    return NO;
  }
  static dispatch_once_t once;
  static BOOL configured;
  dispatch_once(&once, ^{
    configured = [GMSServices provideAPIKey:key];
  });
  return configured;
}

@interface HUIGoogleMapHost () <GMSMapViewDelegate>
@end

@implementation HUIGoogleMapHost {
  GMSMapView* _map;
  NSDictionary* _options;
  NSMutableDictionary<NSString*, GMSMarker*>* _markers;
  NSMutableDictionary<NSString*, GMSPolyline*>* _lines;
  NSUInteger _generation;
  BOOL _ready;
  BOOL _initialized;
  BOOL _loaded;
  BOOL _disposed;
}

- (void)post:(NSString*)name value:(id)value {
  NSUInteger generation = _generation;
  __weak HUIGoogleMapHost* weakSelf = self;
  dispatch_async(dispatch_get_main_queue(), ^{
    HUIGoogleMapHost* host = weakSelf;
    if (host && !host->_disposed && generation == host->_generation && host.emit) {
      host.emit(name, value);
    }
  });
}

- (void)syncAvailability {
  NSUInteger generation = _generation;
  __weak HUIGoogleMapHost* weakSelf = self;
  dispatch_async(dispatch_get_main_queue(), ^{
    HUIGoogleMapHost* host = weakSelf;
    if (host && generation == host->_generation && host.emit) {
      host.emit(@"availability", @(host->_ready));
    }
  });
}

- (void)fail:(NSString*)code message:(NSString*)message {
  [self releaseMap];
  UILabel* label = [[UILabel alloc] initWithFrame:self.bounds];
  label.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
  label.numberOfLines = 0;
  label.textAlignment = NSTextAlignmentCenter;
  label.text = message;
  [self addSubview:label];
  [self syncAvailability];
  [self post:@"failed" value:@{@"code" : code, @"message" : message}];
}

- (void)applyOptions:(NSDictionary*)options {
  if (_disposed) {
    return;
  }
  NSDictionary* previous = _options;
  _options = options;
  @try {
    if (![previous[@"iosId"] isEqual:options[@"iosId"]]) {
      [self releaseMap];
      previous = nil;
      if (!ConfigureServices()) {
        [self fail:@"missingApiKey" message:@"Configure the Google Maps iOS API key."];
        return;
      }
      GMSMapViewOptions* setup = [GMSMapViewOptions new];
      NSString* mapID = options[@"iosId"];
      if (mapID.length > 0) {
        setup.mapID = [[GMSMapID alloc] initWithIdentifier:mapID];
      }
      _map = [[GMSMapView alloc] initWithOptions:setup];
      _map.delegate = self;
      _markers = [NSMutableDictionary dictionary];
      _lines = [NSMutableDictionary dictionary];
      [self addSubview:_map];
      [self syncAvailability];
    }
    if (!_map) {
      return;
    }
    if (![previous[@"type"] isEqual:options[@"type"]]) {
      _map.mapType = MapType(options[@"type"]);
    }
    _map.trafficEnabled = [options[@"traffic"] boolValue];
    _map.settings.compassButton = [options[@"compass"] boolValue];
    NSDictionary* gestures = options[@"gestures"];
    _map.settings.scrollGestures = [gestures[@"scroll"] boolValue];
    _map.settings.zoomGestures = [gestures[@"zoom"] boolValue];
    _map.settings.rotateGestures = [gestures[@"rotate"] boolValue];
    _map.settings.tiltGestures = [gestures[@"tilt"] boolValue];
    if (![previous[@"padding"] isEqual:options[@"padding"]]) {
      NSDictionary* padding = options[@"padding"];
      _map.padding = UIEdgeInsetsMake([padding[@"top"] doubleValue], [padding[@"left"] doubleValue],
                                      [padding[@"bottom"] doubleValue], [padding[@"right"] doubleValue]);
    }
    if (![previous[@"markers"] isEqual:options[@"markers"]]) {
      [self updateMarkers:options[@"markers"]];
    }
    if (![previous[@"polylines"] isEqual:options[@"polylines"]]) {
      [self updateLines:options[@"polylines"]];
    }
    [self setNeedsLayout];
  } @catch (NSException* exception) {
    [self fail:@"initializationFailed" message:@"Could not configure Google Maps."];
  }
}

- (void)updateMarkers:(NSArray*)markers {
  NSMutableSet* removed = [NSMutableSet setWithArray:_markers.allKeys];
  for (NSDictionary* item in markers) {
    NSString* identifier = item[@"id"];
    [removed removeObject:identifier];
    GMSMarker* marker = _markers[identifier] ?: [GMSMarker new];
    marker.position = Coordinate(item[@"position"]);
    marker.title = item[@"title"];
    marker.snippet = item[@"snippet"];
    marker.userData = identifier;
    if (!_markers[identifier]) {
      marker.map = _map;
      _markers[identifier] = marker;
    }
  }
  for (NSString* identifier in removed) {
    _markers[identifier].map = nil;
    [_markers removeObjectForKey:identifier];
  }
}

- (void)updateLines:(NSArray*)lines {
  NSMutableSet* removed = [NSMutableSet setWithArray:_lines.allKeys];
  for (NSDictionary* item in lines) {
    NSString* identifier = item[@"id"];
    [removed removeObject:identifier];
    GMSMutablePath* path = [GMSMutablePath path];
    for (NSDictionary* point in item[@"points"]) {
      [path addCoordinate:Coordinate(point)];
    }
    GMSPolyline* line = _lines[identifier] ?: [GMSPolyline polylineWithPath:path];
    line.path = path;
    line.strokeWidth = [item[@"width"] doubleValue];
    line.strokeColor = StrokeColor([item[@"color"] unsignedIntValue]);
    if (!_lines[identifier]) {
      line.map = _map;
      _lines[identifier] = line;
    }
  }
  for (NSString* identifier in removed) {
    _lines[identifier].map = nil;
    [_lines removeObjectForKey:identifier];
  }
}

- (void)didMoveToWindow {
  [super didMoveToWindow];
  if (!self.window && _ready) {
    _ready = NO;
    [self syncAvailability];
  }
  [self setNeedsLayout];
}

- (void)layoutSubviews {
  [super layoutSubviews];
  if (!_map || _disposed) {
    return;
  }
  _map.frame = self.bounds;
  CGRect viewport = UIEdgeInsetsInsetRect(self.bounds, _map.padding);
  BOOL usable = self.window != nil && viewport.size.width > 0 && viewport.size.height > 0;
  if (usable == _ready) {
    return;
  }
  _ready = usable;
  [self syncAvailability];
  if (_ready && !_initialized) {
    _initialized = YES;
    [self performCommand:@"move" arguments:_options[@"initialCamera"]];
    [self post:@"ready" value:nil];
  }
}

- (BOOL)performCommand:(NSString*)command arguments:(id)args {
  if (!_ready || !_map || _disposed) {
    return NO;
  }
  @try {
    if ([command isEqualToString:@"stop"]) {
      [_map.layer removeAllAnimations];
      return YES;
    }
    GMSCameraUpdate* update;
    if ([command isEqualToString:@"zoomBy"]) {
      update = [GMSCameraUpdate zoomBy:[args floatValue]];
    } else if ([args[@"kind"] isEqualToString:@"bounds"]) {
      CGFloat margin = [args[@"margin"] doubleValue];
      CGRect viewport = UIEdgeInsetsInsetRect(_map.bounds, _map.padding);
      if (MIN(viewport.size.width, viewport.size.height) <= 2 * margin) {
        [self post:@"failed" value:@{@"code" : @"cameraUpdateFailed", @"message" : @"Insufficient map area."}];
        return NO;
      }
      update = [GMSCameraUpdate fitBounds:Bounds(args) withPadding:margin];
    } else {
      GMSCameraPosition* camera = [[GMSCameraPosition alloc] initWithTarget:Coordinate(args)
                                                                       zoom:[args[@"zoom"] floatValue]
                                                                    bearing:[args[@"bearing"] doubleValue]
                                                               viewingAngle:[args[@"tilt"] doubleValue]];
      update = [GMSCameraUpdate setCamera:camera];
    }
    if ([command isEqualToString:@"animate"]) {
      [_map animateWithCameraUpdate:update];
    } else {
      [_map moveCamera:update];
    }
    return YES;
  } @catch (NSException* exception) {
    [self post:@"failed" value:@{@"code" : @"cameraUpdateFailed", @"message" : @"Camera update failed."}];
    return NO;
  }
}

- (void)mapViewSnapshotReady:(GMSMapView*)map {
  if (map == _map && _initialized && !_loaded) {
    _loaded = YES;
    [self post:@"loaded" value:nil];
  }
}

- (void)mapView:(GMSMapView*)map didTapAtCoordinate:(CLLocationCoordinate2D)coordinate {
  if (map == _map && _ready) {
    [self post:@"clicked" value:Location(coordinate)];
  }
}

- (void)mapView:(GMSMapView*)map didLongPressAtCoordinate:(CLLocationCoordinate2D)coordinate {
  if (map == _map && _ready) {
    [self post:@"longPressed" value:Location(coordinate)];
  }
}

- (BOOL)mapView:(GMSMapView*)map didTapMarker:(GMSMarker*)marker {
  return map == _map && _ready && self.emit && [marker.userData isKindOfClass:NSString.class] &&
         self.emit(@"markerClicked", marker.userData);
}

- (void)mapView:(GMSMapView*)map idleAtCameraPosition:(GMSCameraPosition*)camera {
  if (map != _map || !_ready) {
    return;
  }
  GMSCoordinateBounds* bounds = [[GMSCoordinateBounds alloc] initWithRegion:map.projection.visibleRegion];
  [self post:@"cameraIdle" value:@{
    @"camera" : @{
      @"target" : Location(camera.target),
      @"zoom" : @(camera.zoom),
      @"bearing" : @(camera.bearing),
      @"tilt" : @(camera.viewingAngle),
    },
    @"southwest" : Location(bounds.southWest),
    @"northeast" : Location(bounds.northEast),
  }];
}

- (void)releaseMap {
  ++_generation;
  _ready = NO;
  _initialized = NO;
  _loaded = NO;
  _map.delegate = nil;
  [_map clear];
  _map = nil;
  _markers = nil;
  _lines = nil;
  for (UIView* child in self.subviews) {
    [child removeFromSuperview];
  }
}

- (void)dispose {
  _disposed = YES;
  self.emit = nil;
  [self releaseMap];
  _options = nil;
}

@end
