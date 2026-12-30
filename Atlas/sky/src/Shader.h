#pragma once
#include "AtlasDomain.hpp"
#import <Foundation/Foundation.h>
static inline NSString* downsShader(NSString *dir,NSError **error) {
    NSString* shared=[NSString stringWithContentsOfFile:[dir stringByAppendingPathComponent:@"Elements.h"] encoding:NSUTF8StringEncoding error:error];
    if(!shared)return nil;
    NSString* source=[NSString stringWithContentsOfFile:[dir stringByAppendingPathComponent:@"Slope.metal"] encoding:NSUTF8StringEncoding error:error];
    if(!source)return nil;
    NSMutableString *grid=[NSMutableString stringWithFormat:
        @"\n#include <metal_stdlib>\nusing namespace metal;\nconstant float2 xcSW=float2(%d,%d);\n"
         "constant float2 xcNE=float2(%d,%d);\nconstant int2 xcBands[%d]={",
        xc::west,xc::south,xc::east,xc::north,xc::rows];
    for(auto b:xc::bands)[grid appendFormat:@"int2(%d,%d),",b.left,b.right];
    [grid appendString:@"};\n"];
    [grid appendFormat:@"constant float2 gbSW=float2(%d,%d);\nconstant uint2 detailedRows[%d]={",
        gb::west,gb::south,gb::rows];
    for(int j=0;j<gb::rows;++j){
        unsigned bits[2]{};
        for(int i=0;i<gb::columns;++i)
            if(gb::detailed(gb::west+12000*i+1,gb::south+12000*j+1))bits[i/32]|=1u<<(i%32);
        [grid appendFormat:@"uint2(%uu,%uu),",bits[0],bits[1]];
    }
    [grid appendString:@"};\n"];
    return [shared stringByAppendingFormat:@"\n%@%@",grid,source];
}
