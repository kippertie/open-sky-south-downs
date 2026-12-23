#pragma once
#import <Cocoa/Cocoa.h>
#include "Scene.hpp"
namespace soaring {struct DayFrame;}
@interface LandscapeView : NSView
- (instancetype)initWithFrame:(NSRect)area scene:(Scene&)s;
- (void)presentScene:(Scene&)s weather:(const Weather&)w;
- (void)presentScene:(Scene&)s lighting:(soaring::DayFrame*)lighting;
- (void)readAhead:(Scene&)s;
- (double)gpuMS;
- (BOOL)refiningTrees;
- (BOOL)hasMetal;
- (void)setFlightActive:(BOOL)active;
- (BOOL)usingMetal;
#ifdef DOWNS_FLIGHT_TEST
- (NSString*)metalDeviceName;
#endif
- (void)toggleRenderer;
@end
