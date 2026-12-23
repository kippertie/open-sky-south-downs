#pragma once
#include "FES.hpp"
#import <Cocoa/Cocoa.h>

// One FCU display for the 3D panel and the enlarged, interactive instrument.
// Sized in 256 x 200 reference pixels. The simulator does not model BMS cells.
namespace fcuscreen {
inline NSColor* paint(int n,double a=1.){
    return [NSColor colorWithSRGBRed:(n>>16&255)/255. green:(n>>8&255)/255. blue:(n&255)/255. alpha:a];
}
inline void draw(const fes::State& m,double time,NSRect frame){
    using namespace fes;
    if(!m.display)return;
    auto g=NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(g);
    CGContextTranslateCTM(g,frame.origin.x,frame.origin.y);
    CGContextScaleCTM(g,frame.size.width/256.,frame.size.height/200.);
    auto outline=[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(0,0,256,200) xRadius:6 yRadius:6];
    [outline addClip];
    auto box=[](double x,double y,double w,double h,int ink){
        [paint(ink) setFill];NSRectFill(NSMakeRect(x,y,w,h));
    };
    constexpr int on=0xf5f8ff,muted=0xb9cde5,green=0xc8f58b,red=0xff4c36,yellow=0xffcf48,bg=0x0c172b;
    auto line=[](NSString* s,double x,double y,double px,int ink,double a=.5){
        auto font=[NSFont monospacedDigitSystemFontOfSize:px weight:NSFontWeightSemibold];
        NSDictionary* attrs=@{NSFontAttributeName:font,NSForegroundColorAttributeName:paint(ink)};
        auto size=[s sizeWithAttributes:attrs];
        [s drawAtPoint:{x-size.width*a,y-size.height*.5} withAttributes:attrs];
    };
    auto label=[&](NSString* s,double x,double y){line(s,x,y,12,muted);};
    auto num=[&](double v,int places=0){return [NSString stringWithFormat:@"%.*f",places,v];};
    box(0,0,256,200,bg);
    if(!m.lit()){
        line(@"FES",128,125,41,on);
        line(@"FRONT ELECTRIC SUSTAINER",128,89,13,muted);
        box(28,53,200,3,0x34425b);box(28,53,200*m.boot/1.35,3,green);
        line(@"System check",128,32,14,on);
    }else{
        bool brake=m.braking()&&std::fmod(time,.39)<.25;
        line(m.ready||m.rpm>1.?num(m.rpm):@"– –",8,177,30,on,0);
        label(@"RPM",113,181);
        line(m.ready?num(m.watts*.001,1):@"– –",216,177,30,on,1);
        label(@"kW",235,176);
        box(9,151,238,4,0x38536f);
        box(9,151,brake?238:238.*m.command/220.,5,brake?red:0x74dfd6);
        box(8,119,192,26,muted);box(10,121,188,22,bg);
        int fuel=m.fraction()*100;
        for(int j=0;j<10;j++){
            box(12+j*18.5,123,16,18,0x23314b);
            box(12+j*18.5,123,16*std::clamp(m.fraction()*10.-j,0.,1.),18,fuel>18?on:yellow);
        }
        line(num(std::floor(m.minutes())),226,137,19,on);
        label(@"min",226,121);
        label(@"Motor",39,105);label(@"Control",126,105);label(@"Packs",211,105);
        auto temp=[&](double n,double x,bool battery=false){
            int ink=n>=(battery?55:90)?red:n>=(battery?45:70)?yellow:on;
            line([num(n) stringByAppendingString:@"°C"],x,86,20,ink);
        };
        temp(m.motor,39);temp(m.controller,126);temp(m.battery,211,true);
        label(@"Voltage",62,63);label(@"Current",188,63);
        line(m.ready?[num(m.volts) stringByAppendingString:@" V"]:@"– – V",62,38,25,m.volts<95.?yellow:on);
        line(m.ready?[num(m.amps,1) stringByAppendingString:@" A"]:@"– – A",188,38,25,on);
        auto a=m.status();
        if(a==Advice::None){
            line(m.ready?@"CONTROLLER READY":(m.power?@"CONNECTING":@"NO DATA FROM CONTROLLER"),128,11,12,m.ready?green:muted);
        }else{
            int ink=danger(a)?red:a==Advice::Parked?green:a==Advice::Align?muted:yellow;
            box(0,0,256,23,ink);
            line([NSString stringWithUTF8String:caption(a)],128,11,15,bg);
        }
    }
    CGContextRestoreGState(g);
}
}
