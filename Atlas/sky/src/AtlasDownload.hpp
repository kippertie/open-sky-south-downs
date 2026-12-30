#pragma once
#include "XCAirspace.hpp"

// A single, user-initiated request for the full edition in force today.
// No catalogue scraping, login, location, flight plan or telemetry.
@interface SDUKAIPDownload : NSObject <NSURLSessionDataDelegate> {
    NSMutableData *_bytes;
    NSString *_error;
    NSURL *_url;
    NSURLSession *_session;
    NSWindow *_window;
    BOOL _active;
    BOOL _accepted;
    skychart::Chart _chart;
}
-(BOOL)run;
@end
@implementation SDUKAIPDownload
-(void)URLSession:(NSURLSession*)s task:(NSURLSessionTask*)task
 willPerformHTTPRedirection:(NSHTTPURLResponse*)response newRequest:(NSURLRequest*)req
 completionHandler:(void (^)(NSURLRequest*))reply{
    reply(nil);
}
-(void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)task
 didReceiveResponse:(NSURLResponse*)response completionHandler:(void (^)(NSURLSessionResponseDisposition))reply{
    if(![response isKindOfClass:NSHTTPURLResponse.class]||[(NSHTTPURLResponse*)response statusCode]!=200||
        ![response.URL isEqual:_url]||response.expectedContentLength>(16<<20)){
        _error=@"NATS did not return this cycle’s full file. Check the Mac’s date and connection and try again later.";
        reply(NSURLSessionResponseCancel);return;
    }
    _accepted=YES;reply(NSURLSessionResponseAllow);
}
-(void)URLSession:(NSURLSession*)session dataTask:(NSURLSessionDataTask*)task didReceiveData:(NSData*)data{
    if(!_accepted||data.length>(16<<20)-_bytes.length){
        _error=@"The UK AIP response exceeded the download limit.";[task cancel];return;
    }
    [_bytes appendData:data];
}
-(void)URLSession:(NSURLSession*)session task:(NSURLSessionTask*)task didCompleteWithError:(NSError*)error{
    @autoreleasepool{
        if(!_error&&error)_error=error.localizedDescription;
        if(!_error&&_accepted){
            NSString *reason=nil;
            _chart=skychart::decode(_bytes,time(nullptr),&reason);
            if(!_chart)_error=reason;
        }
        // A user cancellation while parsing never writes a file, changes the
        // chart or dismisses an unrelated sheet.
        [self performSelectorOnMainThread:@selector(ready:) withObject:nil waitUntilDone:NO
            modes:@[NSModalPanelRunLoopMode,NSDefaultRunLoopMode]];
    }
}
-(void)ready:(id)sender{
    if(_active&&NSApp.modalWindow==_window)[NSApp stopModalWithCode:NSModalResponseOK];
}
-(BOOL)run{
    auto start=skychart::cycle(time(nullptr));
    _url=skychart::fileURL(start);
    auto progress=[NSAlert new];
    progress.messageText=@"Loading UK airspace";
    progress.informativeText=[NSString stringWithFormat:@"NATS UK AIP  ·  %@\nDownloading and verifying the full edition.",skychart::dates(start)];
    auto indicator=[[NSProgressIndicator alloc]initWithFrame:NSMakeRect(0,0,320,15)];
    indicator.indeterminate=YES;[indicator startAnimation:nil];
    progress.accessoryView=indicator;
    [progress addButtonWithTitle:@"Cancel"].keyEquivalent=@"\033";
    _window=progress.window;
    auto cfg=NSURLSessionConfiguration.ephemeralSessionConfiguration;
    cfg.HTTPCookieStorage=nil;cfg.URLCache=nil;cfg.URLCredentialStorage=nil;
    cfg.HTTPShouldSetCookies=NO;cfg.timeoutIntervalForRequest=25;cfg.timeoutIntervalForResource=85;
    cfg.requestCachePolicy=NSURLRequestReloadIgnoringLocalCacheData;
    _bytes=[NSMutableData data];_active=YES;
    _session=[NSURLSession sessionWithConfiguration:cfg delegate:self delegateQueue:nil];
    [[_session dataTaskWithURL:_url] resume];
    NSInteger button=[progress runModal];
    _active=NO;
    [_session invalidateAndCancel];_session=nil;
    [_window orderOut:nil];_window=nil;
    if(button!=NSModalResponseOK)return NO;
    if(!_chart||!_chart->current(time(nullptr))){
        auto info=[NSAlert new];info.messageText=@"UK airspace could not be updated";
        auto previous=skychart::local()?@"The verified current chart is still in use.":@"Airspace is off. No substitute chart is shown.";
        info.informativeText=[NSString stringWithFormat:@"%@\n\n%@",_error?:@"The AIRAC cycle has changed. Please try again.",previous];
        [info runModal];return NO;
    }
    BOOL saved=skychart::remember(_bytes,_chart);
    std::atomic_store(&skychart::localAtlas,_chart);
    if(!saved){
        auto warning=[NSAlert new];warning.messageText=@"Airspace loaded for this session";
        warning.informativeText=@"The chart passed its checks, but the Mac couldn’t save the offline copy.";
        [warning runModal];
    }
    return YES;
}
@end
namespace skychart {
// Returns true when a new chart is ready to inspect.
inline bool manage(){
    auto current=load(nil);
    bool present=current->current(time(nullptr));
    auto alert=[NSAlert new];
    alert.messageText=present?@"UK airspace is up to date":@"Load current UK airspace";
    auto interval=dates(cycle(time(nullptr)));
    auto info=present?[NSString stringWithFormat:@"%zu layers on this Mac. Download again to replace this edition.",current->zones.size()]:
        @"Download one file directly from NATS. Atlas checks its date and integrity, then caches it on this Mac for offline use during this cycle.";
    alert.informativeText=[NSString stringWithFormat:
        @"UK AIP  ·  %@\n\n%@\n\nFor simulation only. Selected permanent airspace, including conditional areas. No NOTAMs, activation times, exemptions or MATZ. Flight levels are nominal.\n\nBy downloading you agree to the NATS terms. Keep your copy private. No route or flight data is sent.",
        interval,info];
    auto link=[NSTextField labelWithString:@""];
    link.attributedStringValue=[[NSAttributedString alloc]initWithString:@"NATS UK AIS terms and conditions"
        attributes:@{NSLinkAttributeName:[NSURL URLWithString:@"https://nats-uk.ead-it.com/cms-nats/opencms/en/agb/"],
        NSFontAttributeName:[NSFont systemFontOfSize:12.],NSForegroundColorAttributeName:NSColor.linkColor}];
    link.allowsEditingTextAttributes=YES;link.selectable=YES;link.frame=NSMakeRect(0,0,335,21);
    alert.accessoryView=link;
    [alert addButtonWithTitle:present?@"Download again":@"Download & open map"];
    [alert addButtonWithTitle:@"Cancel"];
    bool removable=present||stored();
    if(removable)[alert addButtonWithTitle:present?@"Remove":@"Remove old copy"];
    auto response=[alert runModal];
    if(response==NSAlertThirdButtonReturn&&removable){forget();return false;}
    if(response!=NSAlertFirstButtonReturn)return false;
    return [[SDUKAIPDownload new] run];
}
} // namespace skychart
