#pragma once
// Shared flight and keyboard dialogs. Keep the scene and track parked while editing.
@interface SDFlightSheet : NSPanel <NSWindowDelegate>
+(SDFlightSheet*)sheetWithPage:(NSView*)page title:(NSString*)title accept:(NSString*)accept note:(NSString*)note;
+(BOOL)present:(NSView*)page title:(NSString*)title accept:(NSString*)accept note:(NSString*)note parent:(NSWindow*)owner;
@end
namespace deck {
inline NSColor* amber(){return [NSColor colorWithSRGBRed:1 green:.79 blue:.44 alpha:1];}
inline NSColor* mint(){return [NSColor colorWithSRGBRed:.46 green:.89 blue:.84 alpha:1];}
inline NSColor* navy(){return [NSColor colorWithSRGBRed:.046 green:.094 blue:.126 alpha:1];}
inline NSTextField* label(NSView *v,NSString *name,double x,double y,double w,double size=13.,NSColor *colour=nil,CGFloat weight=NSFontWeightRegular){
    auto field=[NSTextField labelWithString:name];
    field.font=[NSFont systemFontOfSize:size weight:weight];field.textColor=colour?:NSColor.labelColor;
    field.frame=NSMakeRect(x,y,w,ceil(size*1.45));
    field.lineBreakMode=NSLineBreakByTruncatingTail;
    [v addSubview:field];return field;
}
inline void rule(NSView *v,NSRect frame){
    auto line=[[NSBox alloc]initWithFrame:frame];line.boxType=NSBoxSeparator;
    [v addSubview:line];
}
}
@implementation SDFlightSheet
-(void)approve:(id)sender{[NSApp stopModalWithCode:NSModalResponseOK];}
-(void)cancelOperation:(id)sender{[NSApp stopModalWithCode:NSModalResponseCancel];}
-(BOOL)windowShouldClose:(NSWindow*)sender{[self cancelOperation:nil];return NO;}
+(SDFlightSheet*)sheetWithPage:(NSView*)page title:(NSString*)title accept:(NSString*)accept note:(NSString*)note{
    double width=page.frame.size.width+48,height=page.frame.size.height+126;
    SDFlightSheet *sheet=[[SDFlightSheet alloc]initWithContentRect:NSMakeRect(0,0,width,height)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
    sheet.title=title;sheet.titleVisibility=NSWindowTitleHidden;sheet.titlebarAppearsTransparent=YES;
    sheet.releasedWhenClosed=NO;sheet.delegate=sheet;sheet.hidesOnDeactivate=NO;
    sheet.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    sheet.backgroundColor=deck::navy();
    auto v=sheet.contentView;
    deck::label(v,title,24,height-40,width-48,23,nil,NSFontWeightSemibold);
    deck::label(v,note,24,height-60,width-48,13,NSColor.secondaryLabelColor);
    [page setFrameOrigin:NSMakePoint(24,56)];[v addSubview:page];
    deck::rule(v,NSMakeRect(24,52,width-48,1));
    NSButton *ok=[NSButton buttonWithTitle:accept?:@"Done" target:sheet action:@selector(approve:)];
    ok.frame=NSMakeRect(width-160,11,142,32);ok.keyEquivalent=accept?@"":@"\r";[v addSubview:ok];
    if([page respondsToSelector:@selector(setAcceptButton:)]){
        ok.keyEquivalent=@"";
        [page setValue:ok forKey:@"acceptButton"];
    }
    if(accept){
        NSButton *back=[NSButton buttonWithTitle:@"Cancel" target:sheet action:@selector(cancelOperation:)];
        back.frame=NSMakeRect(width-255,11,94,32);back.keyEquivalent=@"\033";[v addSubview:back];
    }
    return sheet;
}
+(BOOL)present:(NSView*)page title:(NSString*)title accept:(NSString*)accept note:(NSString*)note parent:(NSWindow*)owner{
    auto sheet=[self sheetWithPage:page title:title accept:accept note:note];
    double width=sheet.contentView.frame.size.width;
    NSScreen *screen=owner.screen?:NSScreen.mainScreen;
    NSRect area=screen.visibleFrame, anchor=owner?owner.frame:area;
    NSRect proposed=NSMakeRect(NSMidX(anchor)-width*.5,NSMidY(anchor)-sheet.frame.size.height*.5,width,sheet.frame.size.height);
    [sheet setFrameOrigin:[sheet constrainFrameRect:proposed toScreen:screen].origin];
    [sheet makeKeyAndOrderFront:nil];
    BOOL yes=[NSApp runModalForWindow:sheet]==NSModalResponseOK;
    [sheet orderOut:nil];sheet.delegate=nil;
    return yes;
}
@end
