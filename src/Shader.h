#pragma once
#import <Foundation/Foundation.h>
static inline NSString* downsShader(NSString *dir,NSError **error) {
    NSString* shared=[NSString stringWithContentsOfFile:[dir stringByAppendingPathComponent:@"Elements.h"] encoding:NSUTF8StringEncoding error:error];
    if(!shared)return nil;
    NSString* source=[NSString stringWithContentsOfFile:[dir stringByAppendingPathComponent:@"Slope.metal"] encoding:NSUTF8StringEncoding error:error];
    return source?[shared stringByAppendingFormat:@"\n%@",source]:nil;
}
